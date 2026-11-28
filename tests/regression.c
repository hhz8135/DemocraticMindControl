#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

#include "../src/democratic_mind_control.c"

struct HfMod { const HfApi *api; };

enum { FIXTURE_CAPACITY = 64 };
static const uint64_t bug = UINT64_C(0x8ff0a839830a7692);
static const uint64_t robot = UINT64_C(0x64ba5f030b114ec1);
static const uint64_t squid = UINT64_C(0x78e1497571012c47);
static const uint64_t seaf = UINT64_C(0x75f7e96af7dcd303);
static Bucket faction_buckets[FIXTURE_CAPACITY], perception_buckets[FIXTURE_CAPACITY];
static Bucket mount_buckets[FIXTURE_CAPACITY];
static Bucket behaviour_buckets[FIXTURE_CAPACITY];
static uint32_t factions[FIXTURE_CAPACITY], observers[FIXTURE_CAPACITY][OBSERVER_STRIDE / 4];
static uint32_t faction_records[FIXTURE_CAPACITY][0x60 / sizeof(uint32_t)];
static uint32_t mount_records[FIXTURE_CAPACITY][6];
static uint32_t behaviour_records[FIXTURE_CAPACITY][0x1f8 / sizeof(uint32_t)];
static Descriptor *perception_owners[FIXTURE_CAPACITY];
static Descriptor *behaviour_owners[FIXTURE_CAPACITY];
static const uint32_t invalid_target = UINT32_MAX;
static unsigned target_resets;
static uintptr_t target_resolution;
static uint8_t generations[FIXTURE_CAPACITY];
static Descriptor descriptors[FIXTURE_CAPACITY];
static float positions[FIXTURE_CAPACITY][3];
static bool dead_entities[FIXTURE_CAPACITY], unavailable_targets[FIXTURE_CAPACITY];
static unsigned ability_calls, ability_type, package_calls, package_releases;
static uint32_t active_state, role;
static bool can_get_resources;
static unsigned completion_logs, completion_converted, completion_living;
static uintptr_t failed_write, unreadable, unreadable_after_write, rollback_blocked;
static unsigned fail_count, unreadable_count, new_writes;
static uint32_t *native_senses, *race_word;
static uintptr_t race_read;
static unsigned race_countdown;

static HfFactionManager faction_manager;
static HfPerceptionManager perception_manager;
static HfMountManager mount_manager;
static HfBehaviourManager behaviour_manager;
static HfEngineEntityIndex entity_index;
static HfHealthManager health;
static PackageEntry package_entries[16];
static HfPackageSystem package_system;
static void *faction_slot, *perception_slot, *mount_slot, *behaviour_slot, *index_slot, *health_slot, *package_slot;
static uint8_t *game_image_fixture;
static HfApi api;
static HfMod mod = {&api};
static HfEventCallback load_callback;
static HfTickCallback tick_callback;
static HfExplosionListener explosion_callback;

static uint32_t slot(uint32_t entity) { return entity & UINT32_C(0x3fffff); }

static uint32_t handle(unsigned i) { return (1u << 22) | i; }

static int mock_read(uintptr_t address, void *out, size_t size)
{
    if (address == unreadable && unreadable_count) {
        --unreadable_count;
        return 1;
    }
    if (address == race_read && race_countdown && !--race_countdown) *race_word = handle(63);
    memcpy(out, (const void *)address, size);
    return 0;
}

static uintptr_t mock_global(HfMod *m, const char *name)
{
    (void)m;
    if (!strcmp(name, "FactionManager")) return (uintptr_t)&faction_slot;
    if (!strcmp(name, "PerceptionManager")) return (uintptr_t)&perception_slot;
    if (!strcmp(name, "MountManager")) return (uintptr_t)&mount_slot;
    if (!strcmp(name, "BehaviourManager")) return (uintptr_t)&behaviour_slot;
    if (!strcmp(name, "EngineEntityIndex")) return (uintptr_t)&index_slot;
    if (!strcmp(name, "HealthManager")) return (uintptr_t)&health_slot;
    if (!strcmp(name, "PackageSystem")) return (uintptr_t)&package_slot;
    return 0;
}

static uint8_t *mock_descriptor(uint32_t entity)
{
    assert(slot(entity) < FIXTURE_CAPACITY);
    Descriptor *id = &descriptors[slot(entity)];
    return id->entity == entity ? (uint8_t *)id : NULL;
}

static void *mock_unit(uint32_t unit)
{
    return unit < FIXTURE_CAPACITY && unit ? positions[unit] : NULL;
}

static const float *mock_position(uint32_t unit, int32_t node)
{
    assert(unit < FIXTURE_CAPACITY && node == 0);
    return positions[unit];
}

static uint8_t mock_target(void *unused, uint32_t entity, void *info)
{
    assert(!unused && !info);
    return !unavailable_targets[slot(entity)];
}

static uint8_t mock_dead(void *manager, uint32_t entity)
{
    assert(manager == &health);
    return dead_entities[slot(entity)];
}

static uint8_t mock_can_get(uint64_t type, uint64_t id)
{
    assert(type == TYPE_PARTICLES && (id == AURA_RESOURCE || id == PULSE_RESOURCE));
    return can_get_resources;
}

static void mock_request(void *system, const uint64_t *ids, uint32_t count)
{
    assert(system == &package_system && *ids == ILLUMINATE_PACKAGE && count == 1);
    package_entries[0] = (PackageEntry){*ids, 1};
    ++package_calls;
}

static void mock_release(void *system, const uint64_t *ids, uint32_t count)
{
    assert(system == &package_system && *ids == ILLUMINATE_PACKAGE && count == 1);
    assert(package_entries[0].reference);
    package_entries[0] = (PackageEntry){0};
    ++package_releases;
}

static uint64_t mock_ability(void *manager, uint32_t entity, uint32_t ability, uint32_t mode,
                             float speed, uint64_t s6, uint64_t s7)
{
    assert(manager == &health && valid_id(entity) && mode == 31 && speed == 2.0f && s6 == 17 && s7 == 32);
    ability_type = ability;
    ++ability_calls;
    return 0xab;
}

static void mock_perception_update(void *manager, float dt)
{
    assert(manager == &perception_manager && dt == 0.016f);
    if (native_senses) *native_senses = 0x20;
}

static void mock_set_target(void *context, const uint8_t *entry)
{
    void *ctx[2];
    memcpy(ctx, context, sizeof ctx);
    const Descriptor *owner = ctx[0];
    const unsigned index = slot(owner->entity);
    uint32_t *record = behaviour_records[index];
    assert(!entry && ctx[1] == record + 2 && record[0x68 / 4] == owner->entity);
    assert(record[0x18 / 4] == record[0x70 / 4] && record[0x78 / 4] == 1);
    record[0x18 / 4] = record[0x70 / 4] = invalid_target;
    record[0x60 / 4] = record[0x78 / 4] = 0;
    ++target_resets;
}

static uint32_t mock_network_entity(HfMod *m, uint32_t network)
{
    assert(m == &mod);
    if (network <= 100 || network >= 100 + FIXTURE_CAPACITY) return UINT32_MAX;
    return descriptors[network - 100].entity;
}

static uintptr_t mock_function(HfMod *m, const char *name)
{
    (void)m;
    if (!strcmp(name, "EntityDescriptor")) return (uintptr_t)mock_descriptor;
    if (!strcmp(name, "UnitFromHandle")) return (uintptr_t)mock_unit;
    if (!strcmp(name, "UnitNodeWorldPosition")) return (uintptr_t)mock_position;
    if (!strcmp(name, "IsValidTarget")) return (uintptr_t)mock_target;
    if (!strcmp(name, "IsDead")) return (uintptr_t)mock_dead;
    if (!strcmp(name, "CanGetResource")) return (uintptr_t)mock_can_get;
    if (!strcmp(name, "RequestPackages")) return (uintptr_t)mock_request;
    if (!strcmp(name, "ReleasePackages")) return (uintptr_t)mock_release;
    if (!strcmp(name, "BehaviourSetTarget")) return target_resolution;
    return 0;
}

static int mock_hook(HfMod *m, const char *name, void *detour, void **original, int32_t priority)
{
    assert(m == &mod && detour && !priority);
    if (!strcmp(name, "StartAbility")) *original = (void *)mock_ability;
    else if (!strcmp(name, "PerceptionUpdate")) *original = (void *)mock_perception_update;
    else if (!strcmp(name, "AiEnemyBudgetDespawnPass")) *original = NULL;
    else return 1;
    return 0;
}

static int mock_on(HfMod *m, HfEvent event, HfEventCallback callback, void *user)
{
    assert(m == &mod && event == HF_EVENT_GAME_LOADED && !user);
    load_callback = callback;
    return 0;
}

static int mock_subscribe(HfMod *m, uint32_t kind, HfListener callback, void *user, int32_t priority)
{
    assert(m == &mod && callback && !user && priority == 0);
    assert(kind == HF_ON_STATE || kind == HF_ON_DAMAGE_PRE || kind == HF_ON_EXPLOSION);
    if (kind == HF_ON_EXPLOSION) explosion_callback = (HfExplosionListener)callback;
    return 1;
}

static int mock_tick(HfMod *m, HfTickCallback callback, void *user)
{
    assert(m == &mod && !user);
    tick_callback = callback;
    return 1;
}

static uint32_t mock_state(HfMod *m)
{
    assert(m == &mod);
    return active_state;
}

static void mock_session(HfMod *m, HfSession *out)
{
    assert(m == &mod);
    out->role = role;
}

static void mock_log(HfMod *m, const char *format, ...)
{
    assert(m == &mod && format && format[0]);
    if (!strcmp(format, "stage=dmc.grenade status=%s converted=%u living=%u")) {
        va_list args;
        va_start(args, format);
        const char *status = va_arg(args, const char *);
        if (!strcmp(status, "complete")) {
            ++completion_logs;
            completion_converted = va_arg(args, unsigned);
            completion_living = va_arg(args, unsigned);
        }
        va_end(args);
    }
}

static const char *mock_build(void) { return "25480438"; }
static const char *wrong_build(void) { return "26568081"; }

static uintptr_t mock_module_base(const char *name, size_t *size)
{
    assert(!strcmp(name, "game.dll"));
    *size = game_image_fixture ? 0x4744000 : 0;
    return (uintptr_t)game_image_fixture;
}

static HfApi api = {
    .version = 20, .size = sizeof(HfApi), .build_id = mock_build, .log = mock_log,
    .on = mock_on, .subscribe = mock_subscribe,
    .on_game_thread = mock_tick, .game_state = mock_state, .session = mock_session,
    .read = mock_read, .global = mock_global, .function = mock_function, .hook_function = mock_hook,
    .entity_of_network = mock_network_entity, .module_base = mock_module_base
};

static bool mock_writable(uintptr_t address)
{
    return address != rollback_blocked && writable_word(address);
}

static bool mock_exchange(uintptr_t address, uint32_t expected, uint32_t replacement)
{
    if (address == failed_write && fail_count && replacement == SUPER_EARTH) {
        --fail_count;
        if (race_word) *race_word = 8;
        return false;
    }
    const bool result = exchange_word(address, expected, replacement);
    if (result && replacement == SUPER_EARTH) {
        ++new_writes;
        if (unreadable_after_write == address) {
            unreadable = address;
            unreadable_count = 1;
        }
    }
    return result;
}

static const WordIo fake_words = {mock_writable, mock_exchange};

static void reset_fixture(void)
{
    memset(&state, 0, sizeof state);
    memset(faction_buckets, 0, sizeof faction_buckets);
    memset(perception_buckets, 0, sizeof perception_buckets);
    memset(mount_buckets, 0, sizeof mount_buckets);
    memset(behaviour_buckets, 0, sizeof behaviour_buckets);
    memset(factions, 0, sizeof factions);
    memset(faction_records, 0, sizeof faction_records);
    memset(observers, 0, sizeof observers);
    memset(mount_records, 0, sizeof mount_records);
    memset(behaviour_records, 0, sizeof behaviour_records);
    memset(perception_owners, 0, sizeof perception_owners);
    memset(behaviour_owners, 0, sizeof behaviour_owners);
    memset(generations, 0, sizeof generations);
    memset(descriptors, 0, sizeof descriptors);
    memset(positions, 0, sizeof positions);
    memset(dead_entities, 0, sizeof dead_entities);
    memset(unavailable_targets, 0, sizeof unavailable_targets);
    memset(package_entries, 0, sizeof package_entries);
    faction_slot = &faction_manager;
    perception_slot = &perception_manager;
    mount_slot = &mount_manager;
    behaviour_slot = &behaviour_manager;
    index_slot = &entity_index;
    health_slot = &health;
    package_slot = &package_system;
    const EntityMap f = {(uintptr_t)faction_buckets, FIXTURE_CAPACITY, 0, 1};
    const EntityMap p = {(uintptr_t)perception_buckets, FIXTURE_CAPACITY, 0, 1};
    const EntityMap m = {(uintptr_t)mount_buckets, FIXTURE_CAPACITY, 0, 1};
    const EntityMap b = {(uintptr_t)behaviour_buckets, FIXTURE_CAPACITY, 0, 1};
    memcpy((uint8_t *)&faction_manager + FACTION_MAP, &f, 20);
    memcpy((uint8_t *)&perception_manager + PERCEPTION_MAP, &p, 20);
    memcpy((uint8_t *)&mount_manager + 0x20, &m, 20);
    memcpy((uint8_t *)&behaviour_manager + 0x40, &b, 20);
    faction_manager.masks = factions;
    void *records = faction_records;
    const uint32_t count = FIXTURE_CAPACITY;
    memcpy((uint8_t *)&faction_manager + 0x12070, &records, sizeof records);
    memcpy((uint8_t *)&faction_manager + 0x1203c, &count, sizeof count);
    perception_manager.records = observers;
    void *owners = perception_owners;
    memcpy((uint8_t *)&perception_manager + PERCEPTION_OWNERS, &owners, sizeof owners);
    mount_manager.records = mount_records;
    const uint32_t counts[] = {count, count, count};
    memcpy((uint8_t *)&behaviour_manager + 0x20, &count, sizeof count);
    memcpy((uint8_t *)&behaviour_manager + 0x2c, counts, sizeof counts);
    behaviour_manager.handles = behaviour_owners;
    behaviour_manager.records = behaviour_records;
    entity_index.size = FIXTURE_CAPACITY;
    entity_index.generations = generations;
    package_system = (HfPackageSystem){.map = package_entries, .capacity = COUNT(package_entries)};
    active_state = HF_STATE_MISSION;
    role = HF_SESSION_HOST;
    can_get_resources = false;
    failed_write = unreadable = unreadable_after_write = rollback_blocked = 0;
    native_senses = race_word = NULL;
    race_read = race_countdown = 0;
    fail_count = unreadable_count = new_writes = 0;
    ability_calls = package_calls = package_releases = 0;
    completion_logs = completion_converted = completion_living = 0;
    explosion_callback = NULL;
    target_resets = 0;
    target_resolution = 0;
    assert(!hellforge_mod_init(&api, &mod));
    load_callback(&mod, HF_EVENT_GAME_LOADED, NULL);
    tick_callback(&mod, 0.016f, NULL);
    assert(explosion_callback && state.authoritative && state.frame.epoch == 1);
}

static uint32_t *observer(unsigned i) { return &observers[i][OBSERVER_ALLIES / 4]; }

static void unit_at(unsigned i, uint64_t resource, uint32_t faction, uint32_t ally,
                    bool perceiver, float x, float y, float z)
{
    assert(i && i < FIXTURE_CAPACITY);
    const uint32_t entity = handle(i);
    descriptors[i] = (Descriptor){.resource = resource, .entity = entity, .unit = i, .network = i + 100, .flags = 1};
    generations[i] = 1;
    faction_buckets[i] = (Bucket){entity, i};
    if (perceiver) {
        perception_buckets[i] = (Bucket){entity, i};
        perception_owners[i] = &descriptors[i];
    }
    factions[i] = faction;
    faction_records[i][3] = faction;
    *observer(i) = ally;
    positions[i][0] = x;
    positions[i][1] = y;
    positions[i][2] = z;
}

static void queue_test_grenade(uint64_t now)
{
    const Grenade grenade = {.when = now};
    enqueue_grenade(&grenade);
}

static void run_pending(const WordIo *io)
{
    World world;
    assert(world_snapshot(&world));
    for (unsigned i = 0; i < 90 && state.pending_count; ++i) {
        repair_transaction(&world);
        process_grenade(&world, io);
    }
    assert(!state.pending_count);
}

static void check_friendly(unsigned i)
{
    assert(factions[i] == SUPER_EARTH && faction_records[i][3] == SUPER_EARTH && *observer(i) == SUPER_EARTH);
}

static void test_distance_and_filters(void)
{
    reset_fixture();
    const float distances[] = {9.0f, 10.1f, 5.0f, 6.0f, 10.0f, 1.0f, 3.0f, 7.0f};
    for (unsigned i = 0; i < COUNT(distances); ++i)
        unit_at(i + 1, bug, 2, 2, true, distances[i], 0, 0);
    unit_at(9, UINT64_C(0x033ebc975913930d), 2, 2, true, .1f, 0, 0); /* unlisted avatar */
    unit_at(10, HF_ENTITY_SEAF_ARTILLERY, 2, 2, true, .1f, 0, 0);
    unit_at(11, HF_ENTITY_AMG43_MACHINE_GUN_SENTRY, 2, 2, true, .1f, 0, 0);
    unit_at(12, HF_ENTITY_EXO45_PATRIOT_EXOSUIT, 2, 2, true, .1f, 0, 0);
    unit_at(13, bug, 2, 2, false, .1f, 0, 0);
    unit_at(14, bug, 2, 2, true, .1f, 0, 0);
    dead_entities[14] = true;
    unit_at(15, bug, 2, 3, true, .1f, 0, 0);
    unit_at(16, bug, 2, 2, true, .1f, 0, 0);
    state.controlled[state.controlled_count++] = descriptors[16];
    unit_at(17, bug, 2, 0, true, .1f, 0, 0);
    unit_at(18, bug, 4, 4, true, .1f, 0, 0);
    unit_at(19, bug, 2, 2, true, NAN, 0, 0);
    unit_at(20, bug, 2, 2, true, .1f, 0, 0);
    descriptors[20].flags = 0;
    unit_at(21, bug, 2, 2, true, .1f, 0, 0);
    unavailable_targets[21] = true;
    unit_at(22, bug, 2, 2, true, .1f, 0, 0);
    generations[22] = 2;
    unit_at(23, robot, 8, 8, true, 0, 0, 8.0f);
    unit_at(24, squid, 4, 4, true, 0, 0, 10.1f);

    queue_test_grenade(1000);
    run_pending(&engine_words);
    const unsigned expected[] = {6, 7, 3, 4, 8, 23, 1, 5};
    assert(state.controlled_count == 1 + COUNT(expected));
    for (unsigned i = 0; i < COUNT(expected); ++i) {
        assert(state.controlled[i + 1].entity == handle(expected[i]));
        check_friendly(expected[i]);
    }
    assert(factions[2] == 2 && factions[24] == 4);
    for (unsigned i = 9; i <= 22; ++i) assert(factions[i] == (i == 18 ? 4u : 2u));
    assert(state.frame.pulse_count == 1);
    assert(completion_logs == 1 && completion_converted == 8 && completion_living == 9);
}

static void test_rollback_and_retry(void)
{
    reset_fixture();
    unit_at(1, bug, 2, 6, true, 1, 0, 0);
    failed_write = (uintptr_t)observer(1);
    fail_count = 1;
    queue_test_grenade(1000);
    World world;
    assert(world_snapshot(&world));
    process_grenade(&world, &fake_words);
    assert(factions[1] == 2 && faction_records[1][3] == 2 && *observer(1) == 6 && !controls(handle(1)));
    assert(state.scan.attempts == 1 && !state.repair.written);
    run_pending(&fake_words);
    check_friendly(1);
    assert(controls(handle(1)));

    reset_fixture();
    unit_at(1, squid, 4, 14, true, 1, 0, 0);
    unreadable_after_write = (uintptr_t)observer(1);
    queue_test_grenade(1000);
    assert(world_snapshot(&world));
    process_grenade(&world, &fake_words);
    assert(factions[1] == 4 && faction_records[1][3] == 4 && *observer(1) == 14 && !controls(handle(1)) && new_writes == 3);
    unreadable_after_write = 0;
    run_pending(&fake_words);
    check_friendly(1);

    reset_fixture();
    unit_at(1, robot, 8, 8, true, 1, 0, 0);
    rollback_blocked = (uintptr_t)observer(1);
    queue_test_grenade(1000);
    run_pending(&fake_words);
    assert(factions[1] == 8 && *observer(1) == 8 && !new_writes && !controls(handle(1)));

    reset_fixture();
    unit_at(1, bug, 2, 2, true, 1, 0, 0);
    failed_write = (uintptr_t)observer(1);
    race_word = &faction_records[1][3];
    fail_count = 1;
    queue_test_grenade(1000);
    assert(world_snapshot(&world));
    process_grenade(&world, &fake_words);
    assert(factions[1] == 2 && faction_records[1][3] == 8 && *observer(1) == 2 && !state.repair.written);
    run_pending(&fake_words);
    assert(!controls(handle(1)));
}

static uint32_t *sense_word(unsigned observer_id, unsigned group, unsigned entry, unsigned offset)
{
    const unsigned base = group < COUNT(sense_counts) ? sense_counts[group] + 8 : FIXED_SENSE_ENTRIES;
    return &observers[observer_id][(base + entry * sizeof(SenseEntry) + offset) / sizeof(uint32_t)];
}

static uint32_t *put_sense(unsigned observer_id, unsigned group, unsigned entry, unsigned target, uint32_t live)
{
    if (group < COUNT(sense_counts)) observers[observer_id][sense_counts[group] / 4] = entry + 1;
    const SenseEntry slot = {.target = handle(target), .data = {0x456789ab}, .live = live, .senses = 0x20};
    memcpy(sense_word(observer_id, group, entry, 0), &slot, sizeof slot);
    return sense_word(observer_id, group, entry, offsetof(SenseEntry, senses));
}

static uint32_t *lock_target(unsigned observer_id, unsigned target)
{
    uint32_t *record = behaviour_records[observer_id];
    behaviour_owners[observer_id] = &descriptors[observer_id];
    behaviour_buckets[observer_id] = (Bucket){handle(observer_id), observer_id};
    record[0x68 / 4] = handle(observer_id);
    record[0x18 / 4] = record[0x70 / 4] = handle(target);
    record[0x78 / 4] = 1;
    return record + 0x18 / 4;
}

static void test_friendly_perception(void)
{
    reset_fixture();
    unit_at(1, HF_ENTITY_WATCHER, 4, 4, true, 1, 0, 0);
    unit_at(2, seaf, 1, 1, true, 2, 0, 0);
    unit_at(3, HELLDIVER, 1, 0, false, 3, 0, 0);
    unit_at(4, HF_ENTITY_GATLING_SENTRY, 1, 1, true, 4, 0, 0);
    unit_at(5, robot, 8, 8, true, 19, 0, 0);
    unit_at(6, squid, 1, 1, true, 6, 0, 0);
    state.controlled[state.controlled_count++] = descriptors[6];
    uint32_t *watcher_seaf = put_sense(1, 0, 0, 2, 1);
    uint32_t *watcher_player = put_sense(1, 1, 0, 3, 1);
    uint32_t *watcher_converted = put_sense(1, 2, 0, 6, 1);
    uint32_t *watcher_hostile = put_sense(1, 2, 1, 5, 1);
    uint32_t *watcher_fixed = put_sense(1, 3, 0, 3, 1);
    uint32_t *unused_fixed = put_sense(1, 3, 1, 3, 0);
    uint32_t *seaf_watcher = put_sense(2, 0, 0, 1, 1);
    uint32_t *sentry_watcher = put_sense(4, 1, 0, 1, 1);
    uint32_t *enemy_watcher = put_sense(5, 2, 0, 1, 1);
    uint32_t *previous_convert_watcher = put_sense(6, 3, 0, 1, 1);
    uint32_t *watcher_lock = lock_target(1, 3);
    uint32_t *seaf_lock = lock_target(2, 1);
    uint32_t *enemy_lock = lock_target(5, 1);
    state.set_target = mock_set_target;
    state.invalid_target_word = (uintptr_t)&invalid_target;

    queue_test_grenade(1000);
    World world;
    assert(world_snapshot(&world));
    failed_write = (uintptr_t)observer(1);
    fail_count = 1;
    process_grenade(&world, &fake_words);
    refresh_friendly_senses(&world, 1000, &fake_words);
    assert(*watcher_seaf && *seaf_watcher && *previous_convert_watcher);
    assert(*watcher_lock == handle(3) && *seaf_lock == handle(1) && !target_resets);
    run_pending(&fake_words);
    check_friendly(1);
    check_friendly(2);
    check_friendly(4);
    native_senses = watcher_seaf;
    update_perception(&perception_manager, 0.016f);
    assert(!*watcher_seaf && !*watcher_player && !*watcher_converted && !*watcher_fixed);
    assert(!*seaf_watcher && !*sentry_watcher && !*previous_convert_watcher);
    assert(*watcher_lock == invalid_target && *seaf_lock == invalid_target && target_resets == 2);
    assert(*enemy_lock == handle(1));
    assert(*watcher_hostile == 0x20 && *enemy_watcher == 0x20 && *unused_fixed == 0x20);
    assert(observers[1][sense_counts[0] / 4] == 1 && *sense_word(1, 0, 0, 0) == handle(2));
    assert(*sense_word(1, 0, 0, 4) == 0x456789ab && *sense_word(1, 0, 0, 0x48) == 1);

    lock_target(1, 5);
    update_perception(&perception_manager, 0.016f);
    assert(*watcher_lock == handle(5) && target_resets == 2);
    lock_target(1, 3);
    behaviour_records[1][0x70 / 4] = handle(2);
    update_perception(&perception_manager, 0.016f);
    assert(*watcher_lock == handle(3) && target_resets == 2);
    lock_target(1, 3);
    behaviour_records[1][0x68 / 4] = handle(2);
    update_perception(&perception_manager, 0.016f);
    assert(*watcher_lock == handle(3) && target_resets == 2);

    observers[1][sense_counts[2] / 4] = SENSE_LIMIT + 1;
    update_perception(&perception_manager, 0.016f);
    assert(*watcher_seaf == 0x20);
    observers[1][sense_counts[2] / 4] = 2;
    perception_owners[1] = &descriptors[2];
    update_perception(&perception_manager, 0.016f);
    assert(*watcher_seaf == 0x20);
    perception_owners[1] = &descriptors[1];

    race_read = (uintptr_t)&observers[1][sense_counts[0] / 4];
    race_countdown = 2;
    race_word = sense_word(1, 0, 0, 0);
    update_perception(&perception_manager, 0.016f);
    assert(*race_word == handle(63) && *watcher_seaf == 0x20);
    native_senses = NULL;
    put_sense(1, 0, 0, 2, 1);
    role = HF_SESSION_JOINER;
    update_perception(&perception_manager, 0.016f);
    assert(*watcher_seaf == 0x20);
}

static bool hit_canceled(unsigned target, unsigned dealer, unsigned owner)
{
    HfDamagePreEvent hit = {.damage = {.target = handle(target), .dealer = dealer, .owner = owner,
                                     .kind = 6, .element = 44, .amount = 30}};
    on_damage_pre(&mod, &hit, NULL);
    assert(hit.damage.amount == 30);
    return hit.cancel != 0;
}

static void test_watcher_damage(void)
{
    reset_fixture();
    unit_at(1, HF_ENTITY_WATCHER, 4, 4, true, 1, 0, 0);
    unit_at(2, seaf, 1, 1, true, 2, 0, 0);
    unit_at(3, HELLDIVER, 1, 0, false, 3, 0, 0);
    unit_at(4, robot, 8, 8, true, 21, 0, 0);
    unit_at(5, UINT64_C(0x12345678), 0, 0, false, 5, 0, 0);
    unit_at(6, HF_ENTITY_WATCHER, 4, 4, true, 20, 0, 0);
    mount_buckets[1] = (Bucket){handle(1), 1};
    mount_records[1][0] = handle(5);
    queue_test_grenade(1000);
    run_pending(&engine_words);
    assert(controls(handle(1)) && !controls(handle(6)));
    assert(hit_canceled(3, 101, 0x7fff) && hit_canceled(3, 0x7fff, 101));
    assert(hit_canceled(3, 105, 0x7fff) && hit_canceled(2, 101, 0x7fff));
    assert(hit_canceled(1, 102, 0x7fff));
    assert(!hit_canceled(4, 101, 0x7fff) && !hit_canceled(3, 106, 0x7fff));
    assert(!hit_canceled(1, 103, 0x7fff) && !hit_canceled(3, 0x7fff, 0x7fff));
    ++generations[5];
    assert(!hit_canceled(3, 105, 0x7fff));
    --generations[5];
    ++descriptors[1].network;
    assert(!hit_canceled(3, 101, 0x7fff) && !hit_canceled(3, 105, 0x7fff));
    --descriptors[1].network;
    *observer(1) = 4;
    assert(!hit_canceled(3, 101, 0x7fff));
}

/* Separate decoded fixture slices at 4AF390, 4AF501 and 4AF6D1. */
static const unsigned char target_code[0x38d] = {
        [0x000] = 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48,
                  0x8b, 0x59, 0x08, 0x48, 0x8b, 0xf1, 0x8b, 0x05, 0x74, 0x48, 0xfd, 0x02, 0x39, 0x43, 0x10, 0x74, 0x6e,
        [0x171] = 0x48, 0x85, 0xd2, 0x0f, 0x84, 0xc7, 0x01, 0x00, 0x00,
        [0x341] = 0x8b, 0x05, 0x49, 0x45, 0xfd, 0x02, 0x41, 0x89, 0x40, 0x10, 0x45, 0x33, 0xc0, 0x48, 0x8b, 0x41,
                  0x08, 0x44, 0x89, 0x40, 0x58, 0x48, 0x8b, 0x41, 0x08, 0x44, 0x88, 0x40, 0x70, 0x48, 0x8b, 0x49,
                  0x08, 0x8b, 0x05, 0x28, 0x45, 0xfd, 0x02, 0x89, 0x41, 0x68, 0x49, 0x8b, 0xcb, 0x48, 0x8b, 0x5c,
                  0x24, 0x20, 0x48, 0x8b, 0x6c, 0x24, 0x28, 0x48, 0x8b, 0x74, 0x24, 0x30, 0x48, 0x8b, 0x7c, 0x24,
                  0x38, 0x41, 0x5f, 0x41, 0x5e, 0x41, 0x5d, 0xe9, 0x73, 0xfc, 0xff, 0xff
};

static void test_target_reset_signature(void)
{
    unsigned char edited[sizeof target_code];
    memcpy(edited, target_code, sizeof target_code);
    assert(verify_target_reset((uintptr_t)(target_code + 0x150)));
    edited[7] = 0x7c; /* The v0.2.0 transcription is refused. */
    assert(!verify_target_reset((uintptr_t)(edited + 0x150)));
    edited[7] = 0x74;
    edited[0x341] ^= 1;
    assert(!verify_target_reset((uintptr_t)(edited + 0x150)));

    reset_fixture();
    game_image_fixture = VirtualAlloc(NULL, 0x4744000, MEM_RESERVE, PAGE_NOACCESS);
    assert(game_image_fixture);
    assert(VirtualAlloc(game_image_fixture + 0x4af000, 0x1000, MEM_COMMIT, PAGE_READWRITE));
    assert(VirtualAlloc(game_image_fixture + 0x3483000, 0x1000, MEM_COMMIT, PAGE_READWRITE));
    uint8_t *decoded = game_image_fixture + TARGET_SETTER - 0x150;
    memcpy(decoded, target_code, sizeof target_code);
    memcpy(game_image_fixture + TARGET_INVALID, &invalid_target, sizeof invalid_target);
    target_resolution = (uintptr_t)game_image_fixture + TARGET_SETTER;
    state.target_retry = 0;
    state.target_attempts = 0;
    decoded[7] = 0x7c;
    service_target_reset(1000);
    assert(!state.set_target && state.target_attempts == 1);
    decoded[7] = 0x74;
    service_target_reset(1499);
    assert(!state.set_target && state.target_attempts == 1);
    service_target_reset(1500);
    assert((uintptr_t)state.set_target == target_resolution &&
           state.invalid_target_word == (uintptr_t)game_image_fixture + TARGET_INVALID);
    assert(VirtualFree(game_image_fixture, 0, MEM_RELEASE));
    game_image_fixture = NULL;
}

static void test_strider_and_capacity(void)
{
    reset_fixture();
    unit_at(1, SCOUT_WALKER, 8, 8, true, 10, 0, 0);
    unit_at(2, SCOUT_RIDER, 8, 8, true, 10, 0, 1.5f);
    unit_at(3, SCOUT_RIDER, 8, 8, true, 5, 0, 1.5f);
    failed_write = (uintptr_t)observer(2);
    fail_count = 1;
    queue_test_grenade(1000);
    World world;
    assert(world_snapshot(&world));
    process_grenade(&world, &fake_words);
    assert(factions[1] == 8 && *observer(1) == 8 && factions[2] == 8 && *observer(2) == 8);
    run_pending(&fake_words);
    check_friendly(1);
    check_friendly(2);
    check_friendly(3);
    assert(state.controlled_count == 3);

    reset_fixture();
    unit_at(1, SCOUT_WALKER, 8, 8, true, 7.7f, 0, 6.37f);
    unit_at(2, SCOUT_RIDER, 8, 8, true, 9.43f, 0, 9.86f);
    unit_at(3, SCOUT_WALKER, 8, 8, true, 11.16f, 0, 9.24f);
    queue_test_grenade(1000);
    run_pending(&engine_words);
    assert(!state.controlled_count && factions[1] == 8 && factions[2] == 8 && factions[3] == 8);

    reset_fixture();
    for (unsigned i = 1; i < TRACK_LIMIT; ++i) state.controlled[state.controlled_count++].entity = handle(i);
    unit_at(48, SCOUT_WALKER, 8, 8, true, 1, 0, 0);
    unit_at(49, SCOUT_RIDER, 8, 8, true, 1, 0, 1.5f);
    unit_at(50, squid, 4, 4, true, 4, 0, 0);
    queue_test_grenade(1000);
    run_pending(&engine_words);
    assert(factions[48] == 8 && factions[49] == 8 && state.controlled_count == TRACK_LIMIT);
    check_friendly(50);

    reset_fixture();
    for (unsigned i = 1; i <= 55; ++i)
        unit_at(i, bug, 2, 2, true, (56 - i) * 0.15f, 0, 0);
    queue_test_grenade(1000);
    run_pending(&engine_words);
    assert(state.controlled_count == TRACK_LIMIT && completion_logs == 1 && completion_converted == TRACK_LIMIT);
    for (unsigned i = 0; i < TRACK_LIMIT; ++i) {
        assert(state.controlled[i].entity == handle(55 - i));
        check_friendly(55 - i);
    }
    for (unsigned i = 1; i <= 7; ++i) assert(factions[i] == 2);

    reset_fixture();
    for (unsigned i = 1; i <= TRACK_LIMIT - 3; ++i) {
        unit_at(i, bug, SUPER_EARTH, SUPER_EARTH, true, 8, 0, 0);
        state.controlled[state.controlled_count++] = descriptors[i];
    }
    for (unsigned i = 46; i <= 55; ++i)
        unit_at(i, bug, 2, 2, true, (56 - i) * 0.5f, 0, 0);
    queue_test_grenade(1000);
    run_pending(&engine_words);
    assert(state.controlled_count == TRACK_LIMIT && completion_converted == 3);
    for (unsigned i = 0; i < 3; ++i) {
        assert(state.controlled[TRACK_LIMIT - 3 + i].entity == handle(55 - i));
        check_friendly(55 - i);
    }
    for (unsigned i = 46; i <= 52; ++i) assert(factions[i] == 2);
}

static HfExplosionEvent g23_event(void)
{
    return (HfExplosionEvent){
        .info = {sizeof(HfExplosionEvent), HF_ON_EXPLOSION, 100},
        .type = HF_EXPLOSION_G23_STUN_DETONATION, .source = handle(20), .position = {0, 1, 2}
    };
}

static DWORD WINAPI explode_off_thread(void *event)
{
    explosion_callback(&mod, event, NULL);
    return 0;
}

static void test_explosion_event(void)
{
    reset_fixture();
    HfExplosionEvent event = g23_event();
    assert(event.type == 220u);
    event.type++;
    explosion_callback(&mod, &event, NULL);
    assert(!state.pending_count && !state.frame.pulse_count && !state.recent_count);
    event.type = HF_EXPLOSION_G23_STUN_DETONATION;
    role = HF_SESSION_JOINER;
    explosion_callback(&mod, &event, NULL);
    role = HF_SESSION_HOST;
    active_state = HF_STATE_SHIP;
    explosion_callback(&mod, &event, NULL);
    active_state = HF_STATE_MISSION;
    event.position[0] = NAN;
    explosion_callback(&mod, &event, NULL);
    event.position[0] = 0;
    HANDLE worker = CreateThread(NULL, 0, explode_off_thread, &event, 0, NULL);
    assert(worker && WaitForSingleObject(worker, 5000) == WAIT_OBJECT_0 && CloseHandle(worker));
    assert(!state.pending_count && !state.frame.pulse_count && !state.recent_count);

    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 1 && state.frame.pulse_count == 1);
    assert(!memcmp(state.frame.pulses[0].position, event.position, sizeof event.position));
    explosion_callback(&mod, &event, NULL);
    ++event.info.update;
    event.position[0] = 0.01f;
    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 1 && state.frame.pulse_count == 1);
    unit_at(1, robot, 8, 8, true, 0, 1, 2);
    on_tick(&mod, 0.016f, NULL);
    check_friendly(1);
    assert(!state.pending_count && completion_logs == 1 && completion_converted == 1);
    explosion_callback(&mod, &event, NULL);
    assert(!state.pending_count && state.frame.pulse_count == 1);
    ++event.source;
    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 1 && state.frame.pulse_count == 2);
    event.info.update += GRENADE_DEDUP_UPDATES + 1;
    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 2 && state.frame.pulse_count == 3);
    event.position[0] = 1.0f;
    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 3 && state.frame.pulse_count == 4);
    for (unsigned i = 0; i < state.recent_count; ++i)
        state.recent[i].when -= GRENADE_DEDUP_MS + 1;
    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 4 && state.frame.pulse_count == 5);

    active_state = HF_STATE_SHIP;
    on_tick(&mod, 0.016f, NULL);
    assert(!state.mission && !state.pending_count && !state.recent_count && !state.frame.pulse_count);
    active_state = HF_STATE_MISSION;
    role = HF_SESSION_SOLO;
    on_tick(&mod, 0.016f, NULL);
    explosion_callback(&mod, &event, NULL);
    assert(state.pending_count == 1 && state.frame.pulse_count == 1);
}

static void test_hooks_and_visual_lifetime(void)
{
    reset_fixture();
    const HfExplosionEvent event = g23_event();
    explosion_callback(&mod, &event, NULL);
    unit_at(1, robot, 8, 8, true, 0, 1, 2);
    unit_at(2, robot, 8, 8, true, 19, 1, 2);
    run_pending(&engine_words);
    const uint32_t blocked[] = {0x125,0x167,0x1d6,0x1d7,0xb26,0x2a7,0x2d7,0x2e8,
                               0x52c,0x64b,0x680,0x71a,0x73a,0x74f,0x78a};
    for (unsigned i = 0; i < COUNT(blocked); ++i) {
        assert(start_ability(&health, handle(1), blocked[i], 31, 2.0f, 17, 32) == 0);
        assert(start_ability(&health, handle(2), blocked[i], 31, 2.0f, 17, 32) == 0xab);
        assert(ability_type == blocked[i]);
    }
    assert(start_ability(&health, handle(1), 0x74e, 31, 2.0f, 17, 32) == 0xab);
    assert(ability_calls == COUNT(blocked) + 1);
    ++descriptors[1].network;
    assert(start_ability(&health, handle(1), blocked[0], 31, 2.0f, 17, 32) == 0xab);
    --descriptors[1].network;

    state.package_due = 0;
    on_tick(&mod, 0.016f, NULL);
    assert(package_calls == 1 && !(state.frame.flags & 2));
    can_get_resources = true;
    state.package_due = 0;
    on_tick(&mod, 0.016f, NULL);
    DmcFrame frame;
    assert(!democratic_mind_control_frame_v1(&frame, sizeof frame - 1));
    assert(democratic_mind_control_frame_v1(&frame, sizeof frame));
    assert(frame.flags == 3 && frame.marker_count == 1 && frame.pulse_count == 1);
    democratic_mind_control_visual_ack_v1(frame.epoch + 1, frame.pulses[0].serial);
    assert(state.frame.pulse_count == 1);
    democratic_mind_control_visual_ack_v1(frame.epoch, frame.pulses[0].serial);
    assert(!state.frame.pulse_count);

    dead_entities[1] = true;
    on_tick(&mod, 0.016f, NULL);
    assert(!state.frame.marker_count && !state.controlled_count);
    active_state = HF_STATE_SHIP;
    on_tick(&mod, 0.016f, NULL);
    assert(!state.frame.flags && state.visual_retiring && !package_releases);
    democratic_mind_control_visual_ack_v1(frame.epoch, 0);
    package_slot = NULL;
    on_tick(&mod, 0.016f, NULL);
    assert(!package_releases && state.package_owner);
    package_slot = &package_system;
    on_tick(&mod, 0.016f, NULL);
    assert(package_releases == 1 && !state.package_owner);
}

static void test_personal_summons(void)
{
    reset_fixture();
    const struct { uint64_t unit; uint32_t ability; } summons[] = {
        {UINT64_C(0xf79cd8bb654397df), 463u}, /* Alpha Commander */
        {UINT64_C(0xd522fd4748d443a5), 463u}, /* Brood Commander, shared summon */
        {UINT64_C(0xdcf8e74212fbee3b), 333u}, /* Impaler */
    };
    for (unsigned i = 0; i < COUNT(summons); ++i) {
        unit_at(i + 1, summons[i].unit, 2, 2, true, 1, 0, 0);
        unit_at(i + 4, summons[i].unit, 2, 2, true, 22, 0, 0);
    }
    queue_test_grenade(1000);
    run_pending(&engine_words);
    for (unsigned i = 0; i < COUNT(summons); ++i) {
        check_friendly(i + 1);
        assert(start_ability(&health, handle(i + 1), summons[i].ability, 31, 2.0f, 17, 32) == 0);
        assert(start_ability(&health, handle(i + 4), summons[i].ability, 31, 2.0f, 17, 32) == 0xab);
        assert(ability_type == summons[i].ability);
    }
    assert(ability_calls == COUNT(summons));
}

static void put_u32(uint8_t *address, uint32_t value) { memcpy(address, &value, sizeof value); }
static void put_ptr(uint8_t *address, const void *value) { memcpy(address, &value, sizeof value); }

static uint32_t get_u32(const uint8_t *address)
{
    uint32_t value;
    memcpy(&value, address, sizeof value);
    return value;
}

static void test_dll(const wchar_t *path)
{
    reset_fixture();
    const HMODULE dll = LoadLibraryW(path);
    assert(dll);
    typedef int (*Init)(const HfApi *, HfMod *);
    typedef int (*Frame)(DmcFrame *, uint32_t);
    typedef void (*Ack)(uint32_t, uint32_t);
    const Init init = (Init)(void *)GetProcAddress(dll, "hellforge_mod_init");
    const Frame frame = (Frame)(void *)GetProcAddress(dll, "democratic_mind_control_frame_v1");
    const Ack ack = (Ack)(void *)GetProcAddress(dll, "democratic_mind_control_visual_ack_v1");
    assert(init && frame && ack);
    api.build_id = wrong_build;
    assert(init(&api, &mod) == 1);
    api.build_id = mock_build;
    explosion_callback = NULL;
    assert(!init(&api, &mod) && explosion_callback);
    active_state = HF_STATE_MISSION;
    role = HF_SESSION_JOINER;
    load_callback(&mod, HF_EVENT_GAME_LOADED, NULL);
    tick_callback(&mod, 0.016f, NULL);
    DmcFrame out;
    assert(frame(&out, sizeof out));
    assert(!out.flags && !out.marker_count && !out.pulse_count);
    const HfExplosionEvent event = g23_event();
    explosion_callback(&mod, &event, NULL);
    assert(frame(&out, sizeof out) && !out.pulse_count);
    role = HF_SESSION_HOST;
    tick_callback(&mod, 0.016f, NULL);
    unit_at(1, robot, 8, 8, true, 0, 1, 2);
    explosion_callback(&mod, &event, NULL);
    assert(frame(&out, sizeof out) && out.pulse_count == 1 &&
           !memcmp(out.pulses[0].position, event.position, sizeof event.position));
    ack(out.epoch, out.pulses[0].serial);
    assert(frame(&out, sizeof out) && !out.pulse_count);
    tick_callback(&mod, 0.016f, NULL);
    check_friendly(1);
    tick_callback(&mod, 0.016f, NULL);
    assert(frame(&out, sizeof out) && out.marker_count == 1 && out.markers[0].entity == handle(1));
    assert(FreeLibrary(dll));
}

static void test_manifest(const wchar_t *path)
{
    FILE *file = _wfopen(path, L"rb");
    assert(file);
    char manifest[4096];
    const size_t length = fread(manifest, 1, sizeof manifest - 1, file);
    assert(length && feof(file) && !ferror(file) && !fclose(file));
    manifest[length] = '\0';
    assert(strstr(manifest, "\"name\": \"民主心灵控制器\""));
    assert(strstr(manifest, "\"id\": \"local.democratic-mind-control\""));
    assert(strstr(manifest, "\"version\": \"0.3.0\""));
}

#include "despawn_regression.h"

int wmain(int argc, wchar_t **argv)
{
    assert(argc == 3);
    test_manifest(argv[2]);
    test_distance_and_filters();
    test_rollback_and_retry();
    test_friendly_perception();
    test_watcher_damage();
    test_target_reset_signature();
    test_strider_and_capacity();
    test_hooks_and_visual_lifetime();
    test_personal_summons();
    test_explosion_event();
    test_despawn_budget();
    test_dll(argv[1]);
    puts("Native regression passed: G-23 event and dedup, nearest-first 10 m and 48 slots, Scout pair, triple-mask rollback, bidirectional sensing, target reset, Watcher damage, reinforcement and summon filters");
    puts("Despawn regression passed: protected and vanilla entries, budget accounting, restoration and joiner passthrough");
    return 0;
}
