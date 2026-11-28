enum {
    DESPAWN_BUDGET = 0x75d380,
    DESPAWN_COUNT = 0x1664,
    DESPAWN_ARRAYS = 0x1688,
    DESPAWN_UNUSED = 0x3483c4c,
    DESPAWN_BATCH = 64,
    DESPAWN_ROW_LIMIT = 4096,
    DESPAWN_LOG_LIMIT = 16
};

typedef struct { uintptr_t descriptors, selection; uint32_t count; } DespawnTable;
typedef struct { uint32_t avatar, score_bits, distance_bits, flags; } DespawnRow;
_Static_assert(sizeof(DespawnRow) == 16 && offsetof(Descriptor, entity) == 8, "AI enemy budget ABI");
typedef struct { uintptr_t descriptor; Descriptor tracked; } DespawnIdentity;
typedef struct {
    DespawnIdentity identity;
    DespawnRow row;
    unsigned index;
    bool masked;
} DespawnMask;

static bool aligned_pointer(uintptr_t address)
{
    return address >= 0x10000 && address < UINT64_C(0x800000000000) && !(address & 7u);
}

static bool despawn_pe(uintptr_t base, size_t size)
{
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 pe;
    return size == 0x4744000 && aligned_pointer(base) && base <= UINTPTR_MAX - size &&
           read_at(base, &dos, sizeof dos) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
           dos.e_lfanew >= 64 && dos.e_lfanew <= 1024 &&
           read_at(base + dos.e_lfanew, &pe, sizeof pe) && pe.Signature == IMAGE_NT_SIGNATURE &&
           pe.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 && pe.FileHeader.NumberOfSections == 16 &&
           pe.FileHeader.TimeDateStamp == 0x6ab3b43f &&
           pe.FileHeader.SizeOfOptionalHeader == sizeof pe.OptionalHeader &&
           pe.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC && pe.OptionalHeader.SizeOfImage == size;
}

static bool despawn_image_ready(void)
{
    size_t size = 0;
    const uintptr_t base = state.api->module_base ? state.api->module_base("game.dll", &size) : 0;
    if (!base) return false;
    if (base != state.despawn_image) {
        state.despawn_image = base;
        state.despawn_image_guard = despawn_pe(base, size) ? GUARD_VERIFIED : GUARD_REFUSED;
        if (state.despawn_image_guard == GUARD_REFUSED)
            state.api->log(state.mod, "stage=dmc.despawn status=image_refused");
    }
    return state.despawn_image_guard == GUARD_VERIFIED && size == 0x4744000;
}

static bool verify_despawn_pins(uintptr_t base)
{
    /* The two gaps cover the EnemyLimits threshold code and distance operand. */
    static const struct { unsigned rva, size; uint64_t hash; } spans[] = {
        {0xa2c030, 0x60, UINT64_C(0x35d3da4cd6ab995d)},
        {0xa2c09b, 0x25, UINT64_C(0x9d33c676e8d3130c)},
        {0xa2c0c4, 0x156, UINT64_C(0xb36a9ef9e2c22fc9)},
        {0xa2c220, 0x1af, UINT64_C(0x64a5783c1cc3f160)}
    };
    if (!state.api->read_code) return false;
    for (unsigned i = 0; i < COUNT(spans); ++i) {
        uint8_t code[0x1af];
        if (state.api->read_code(base + spans[i].rva, code, spans[i].size)) return false;
        uint64_t hash = UINT64_C(0xcbf29ce484222325);
        for (unsigned j = 0; j < spans[i].size; ++j)
            hash = (hash ^ code[j]) * UINT64_C(0x100000001b3);
        if (hash != spans[i].hash) return false;
    }
    return true;
}

static bool despawn_table(uintptr_t budget, DespawnTable *table)
{
    uintptr_t arrays[2];
    if (!read_at(budget + DESPAWN_COUNT, &table->count, sizeof table->count) ||
        !table->count || table->count > DESPAWN_ROW_LIMIT ||
        !read_at(budget + DESPAWN_ARRAYS, arrays, sizeof arrays) ||
        !aligned_pointer(arrays[0]) || !aligned_pointer(arrays[1]) ||
        arrays[0] > UINTPTR_MAX - table->count * sizeof(uintptr_t) ||
        arrays[1] > UINTPTR_MAX - table->count * sizeof(DespawnRow)) return false;
    table->descriptors = arrays[0];
    table->selection = arrays[1];
    return true;
}

static bool despawn_current(uintptr_t budget, const DespawnTable *table,
                            const DespawnMask *mask, uint32_t expected_avatar, bool restoring)
{
    DespawnTable current;
    uintptr_t descriptor;
    Descriptor identity;
    DespawnRow row;
    return despawn_table(budget, &current) && mask->index < current.count &&
           (restoring || current.count == table->count) &&
           current.descriptors == table->descriptors && current.selection == table->selection &&
           read_at(current.descriptors + mask->index * sizeof descriptor, &descriptor, sizeof descriptor) &&
           descriptor == mask->identity.descriptor &&
           descriptor == (uintptr_t)state.descriptor(mask->identity.tracked.entity) &&
           read_at(descriptor, &identity, sizeof identity) && same_identity(&identity, &mask->identity.tracked) &&
           read_at(current.selection + mask->index * sizeof row, &row, sizeof row) &&
           row.avatar == expected_avatar && row.score_bits == mask->row.score_bits &&
           row.distance_bits == mask->row.distance_bits && row.flags == mask->row.flags;
}

static unsigned collect_despawn_masks(const World *world, const DespawnTable *table, uint32_t unused,
                                     DespawnMask masks[TRACK_LIMIT])
{
    DespawnIdentity identities[TRACK_LIMIT];
    unsigned identity_count = 0;
    if (state.controlled_count > TRACK_LIMIT) return 0;
    for (unsigned i = 0; i < state.controlled_count; ++i) {
        const Descriptor *tracked = &state.controlled[i];
        Masks sides;
        if (!tracked_identity(world, tracked, &sides) || state.dead(world->health, tracked->entity)) continue;
        const uintptr_t descriptor = (uintptr_t)state.descriptor(tracked->entity);
        if (descriptor) identities[identity_count++] = (DespawnIdentity){descriptor, *tracked};
    }
    if (!identity_count) return 0;

    unsigned found = 0;
    for (unsigned first = 0; first < table->count; first += DESPAWN_BATCH) {
        uintptr_t descriptors[DESPAWN_BATCH];
        const unsigned remaining = table->count - first;
        const unsigned batch = remaining < DESPAWN_BATCH ? remaining : DESPAWN_BATCH;
        if (!read_at(table->descriptors + first * sizeof descriptors[0],
                     descriptors, batch * sizeof descriptors[0])) return 0;
        for (unsigned offset = 0; offset < batch; ++offset) {
            for (unsigned i = 0; i < identity_count; ++i) {
                if (descriptors[offset] != identities[i].descriptor) continue;
                const unsigned index = first + offset;
                DespawnRow row;
                if (!read_at(table->selection + index * sizeof row, &row, sizeof row)) return 0;
                if (row.avatar == unused || (row.flags & 0xffu)) break;
                if (found == TRACK_LIMIT) return 0;
                masks[found++] = (DespawnMask){identities[i], row, index, false};
                break;
            }
        }
    }
    return found;
}

static void run_despawn_pass(void *arg, const World *world, uint32_t unused, const WordIo *io)
{
    const uintptr_t budget = (uintptr_t)arg;
    DespawnTable table;
    DespawnMask masks[TRACK_LIMIT];
    const unsigned count = despawn_table(budget, &table)
        ? collect_despawn_masks(world, &table, unused, masks) : 0;
    unsigned masked = 0, restored = 0;
    for (unsigned i = 0; i < count; ++i) {
        DespawnMask *mask = &masks[i];
        const uintptr_t field = table.selection + mask->index * sizeof mask->row;
        if (io->writable(field) && despawn_current(budget, &table, mask, mask->row.avatar, false) &&
            io->exchange(field, mask->row.avatar, unused)) {
            mask->masked = true;
            ++masked;
        }
    }

    state.despawn_pass(arg);

    for (unsigned i = 0; i < count; ++i) {
        const DespawnMask *mask = &masks[i];
        if (!mask->masked) continue;
        const uintptr_t field = table.selection + mask->index * sizeof mask->row;
        uint32_t current;
        if (io->writable(field) && despawn_current(budget, &table, mask, unused, true) &&
            io->exchange(field, unused, mask->row.avatar) &&
            read_at(field, &current, sizeof current) && current == mask->row.avatar) ++restored;
    }
    if (restored != masked) {
        state.despawn_guard = GUARD_REFUSED;
        state.api->log(state.mod, "stage=dmc.despawn status=restore_conflict protected=%u restored=%u", masked, restored);
    } else if (masked && state.despawn_logs < DESPAWN_LOG_LIMIT) {
        ++state.despawn_logs;
        state.api->log(state.mod, "stage=dmc.despawn protected=%u restored=%u", masked, restored);
    }
}

static void update_despawn_budget(void *budget)
{
    if (game_thread() && state.mission && state.authoritative && state.controlled_count &&
        state.descriptor && state.dead && authoritative() && despawn_image_ready()) {
        if (state.despawn_guard == GUARD_PENDING) {
            state.despawn_guard = verify_despawn_pins(state.despawn_image) ? GUARD_VERIFIED : GUARD_REFUSED;
            if (state.despawn_guard == GUARD_REFUSED)
                state.api->log(state.mod, "stage=dmc.despawn status=signature_refused");
        }
        const uintptr_t world_base = (uintptr_t)hf_global_ComponentWorld(state.mod);
        World world;
        uint32_t unused;
        if (state.despawn_guard == GUARD_VERIFIED && world_base &&
            (uintptr_t)budget == world_base + DESPAWN_BUDGET &&
            read_at(state.despawn_image + DESPAWN_UNUSED, &unused, sizeof unused) &&
            !valid_id(unused) && world_snapshot(&world)) {
            run_despawn_pass(budget, &world, unused, &engine_words);
            return;
        }
    }
    state.despawn_pass(budget);
}
