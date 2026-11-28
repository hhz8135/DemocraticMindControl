#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#include "vanilla_ai.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define ILLUMINATE_PACKAGE UINT64_C(0x046d4441a6dae0a9)
#define TYPE_PARTICLES UINT64_C(0xa8193123526fad64)
#define PULSE_RESOURCE UINT64_C(0xcb933d06c9985a06)
#define AURA_RESOURCE UINT64_C(0x57ab76de596a437d)
#define SCOUT_WALKER UINT64_C(0xf8131632aa867107)
#define SCOUT_RIDER UINT64_C(0xfb9937035d652c43)
#define HELLDIVER UINT64_C(0x4d1c334d294dfa97)
#define GRENADE_RADIUS_SQUARED (10.0f * 10.0f)
#define GRENADE_DEDUP_DISTANCE_SQUARED (0.05f * 0.05f)

enum {
    FACTION_COUNT = 0x1203c, FACTION_MAP = 0x12050, FACTION_RECORDS = 0x12070,
    FACTION_RECORD_STRIDE = 0x60, FACTION_RECORD_SIDE = 0x0c, MASK_WORDS = 3,
    PERCEPTION_MAP = 0x30, PERCEPTION_OWNERS = 0x48, OBSERVER_STRIDE = 0x13f8,
    OBSERVER_LIMIT = 16384, SENSE_LIMIT = 16, ALLY_SCAN_BATCH = 128,
    OBSERVER_ALLIES = 0x13e8, SUPER_EARTH = 1, TRACK_LIMIT = 48,
    PULSE_LIMIT = 32, GRENADE_LIMIT = 32, RECENT_LIMIT = 32, MAP_LIMIT = 32768,
    SCAN_BATCH = 256, CONVERT_BATCH = 16, PROBE_LIMIT = 128,
    WRITE_ATTEMPTS = 3, ROLLBACK_ATTEMPTS = 6, PACKAGE_DELAY = 2000,
    PACKAGE_INTERVAL = 250, PACKAGE_ATTEMPTS = 8, PULSE_TTL = 3000,
    GRENADE_DEDUP_MS = 500, GRENADE_DEDUP_UPDATES = 2, GRENADE_LOG_LIMIT = 64
};

enum { TARGET_SETTER = 0x4af4e0, TARGET_INVALID = 0x3483c20,
       TARGET_RETRY_MS = 500, TARGET_RETRY_LIMIT = 120 };

typedef struct {
    uint32_t entity, reserved;
    uint64_t resource;
    float position[3];
    uint32_t reserved2;
} DmcMarker;

typedef struct {
    uint32_t serial;
    float position[3];
} DmcPulse;

typedef struct {
    uint32_t epoch, flags, marker_count, pulse_count;
    DmcMarker markers[TRACK_LIMIT];
    DmcPulse pulses[PULSE_LIMIT];
} DmcFrame;
_Static_assert(sizeof(DmcMarker) == 32 && sizeof(DmcPulse) == 16, "Lua item ABI");
_Static_assert(sizeof(DmcFrame) == 2064 && offsetof(DmcFrame, pulses) == 1552, "Lua frame ABI");

typedef struct {
    uint64_t resource;
    uint32_t entity, unit, network, flags;
} Descriptor;

typedef struct { uintptr_t buckets; uint32_t capacity, empty, multiplier; } EntityMap;
typedef struct { uint32_t entity, index; } Bucket;

typedef struct {
    EntityMap faction_map, perception_map;
    uintptr_t perception, factions, faction_records, observer_owners, observers, generations;
    uint32_t faction_count, generation_count;
    void *health;
} World;

typedef struct {
    uintptr_t faction, faction_copy, observer;
    uint32_t old_faction, old_faction_copy, old_observer;
} Masks;

typedef struct {
    Descriptor id;
    float position[3], distance;
} Candidate;

typedef struct {
    Descriptor id;
    Masks masks;
} Conversion;

typedef struct {
    Conversion targets[2];
    unsigned count, written, attempts;
} Transaction;

typedef struct {
    float position[3];
    uint32_t source;
    uint64_t update, when;
} Grenade;

typedef struct {
    EntityMap map;
    size_t count, cursor, next;
    unsigned converted, attempts;
    bool sorted;
    Candidate candidates[MAP_LIMIT];
} Scan;

typedef enum { GUARD_PENDING, GUARD_VERIFIED, GUARD_REFUSED } Guard;

typedef struct {
    const HfApi *api;
    HfMod *mod;
    HfFn_EntityDescriptor descriptor;
    HfFn_UnitFromHandle unit;
    HfFn_UnitNodeWorldPosition position;
    HfFn_IsValidTarget target;
    HfFn_IsDead dead;
    HfFn_CanGetResource can_get;
    HfFn_RequestPackages request;
    HfFn_ReleasePackages release;
    HfFn_StartAbility start_ability;
    HfFn_PerceptionUpdate perception_update;
    HfFn_AiEnemyBudgetDespawnPass despawn_pass;
    HfFn_BehaviourSetTarget set_target;
    uintptr_t invalid_target_word;
    uint64_t target_retry;
    unsigned target_attempts;
    atomic_uint thread;
    uint32_t epoch, pulse_serial;
    bool mission, authoritative, visual_reader, visual_retiring, visual_ready, disabled;
    uintptr_t package_owner;
    unsigned package_attempts;
    uint64_t package_due;
    Descriptor controlled[TRACK_LIMIT];
    uintptr_t despawn_image;
    Guard despawn_image_guard, despawn_guard;
    unsigned despawn_logs, grenade_logs, controlled_count;
    uint32_t ally_scan_cursor;
    unsigned side_samples, watcher_logs, watcher_releases;
    uint64_t watcher_due, watcher_hit_due;
    DmcFrame frame;
    uint64_t pulse_time[PULSE_LIMIT];
    Grenade pending[GRENADE_LIMIT], recent[RECENT_LIMIT];
    unsigned pending_count, recent_count, recent_next;
    Scan scan;
    Transaction repair;
} State;

static State state;
static const uint64_t illuminate_package = ILLUMINATE_PACKAGE;

static bool read_at(uintptr_t address, void *out, size_t size)
{
    return address && size && address <= UINTPTR_MAX - size && !state.api->read(address, out, size);
}

static bool same_identity(const Descriptor *a, const Descriptor *b)
{
    return a->entity == b->entity && a->resource == b->resource &&
           a->network == b->network && a->unit == b->unit;
}

static bool valid_id(uint32_t entity)
{
    return entity != 0 && entity != UINT32_MAX;
}

static bool valid_position(const float p[3])
{
    for (unsigned axis = 0; axis < 3; ++axis)
        if (!isfinite(p[axis]) || fabsf(p[axis]) > 100000.0f) return false;
    return true;
}

static float distance_squared(const float a[3], const float b[3])
{
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x*x + y*y + z*z;
}

static bool read_map(uintptr_t address, EntityMap *map)
{
    return read_at(address, map, 20) && map->buckets &&
           map->capacity && map->capacity <= MAP_LIMIT &&
           !(map->capacity & (map->capacity - 1)) &&
           map->buckets <= UINTPTR_MAX - map->capacity * sizeof(Bucket);
}

static bool same_map(const EntityMap *a, const EntityMap *b)
{
    return a->buckets == b->buckets && a->capacity == b->capacity &&
           a->empty == b->empty && a->multiplier == b->multiplier;
}

static bool map_index(const EntityMap *map, uint32_t entity, uint32_t *index)
{
    if (entity == map->empty) return false;
    const uint32_t limit = map->capacity < PROBE_LIMIT ? map->capacity : PROBE_LIMIT;
    const uint32_t start = entity * map->multiplier;
    for (uint32_t i = 0; i < limit; ++i) {
        Bucket bucket;
        const uint32_t at = (start + i) & (map->capacity - 1);
        if (!read_at(map->buckets + at * sizeof bucket, &bucket, sizeof bucket) ||
            bucket.entity == map->empty) return false;
        if (bucket.entity != entity) continue;
        if (bucket.index >= map->capacity) return false;
        *index = bucket.index;
        return true;
    }
    return false;
}

static bool world_snapshot(World *world)
{
    const uintptr_t faction = (uintptr_t)hf_global_FactionManager(state.mod);
    const uintptr_t perception = (uintptr_t)hf_global_PerceptionManager(state.mod);
    const uintptr_t index = (uintptr_t)hf_global_EngineEntityIndex(state.mod);
    *world = (World){.health = hf_global_HealthManager(state.mod), .perception = perception};
    return faction && perception && index && world->health &&
        read_map(faction + FACTION_MAP, &world->faction_map) &&
        read_map(perception + PERCEPTION_MAP, &world->perception_map) &&
        read_at(faction + FACTION_COUNT, &world->faction_count, sizeof world->faction_count) &&
        read_at(faction + FACTION_RECORDS, &world->faction_records, sizeof world->faction_records) &&
        read_at(faction + offsetof(HfFactionManager, masks), &world->factions, sizeof world->factions) &&
        read_at(perception + PERCEPTION_OWNERS, &world->observer_owners, sizeof world->observer_owners) &&
        read_at(perception + offsetof(HfPerceptionManager, records), &world->observers, sizeof world->observers) &&
        read_at(index + offsetof(HfEngineEntityIndex, size), &world->generation_count, sizeof world->generation_count) &&
        read_at(index + offsetof(HfEngineEntityIndex, generations), &world->generations, sizeof world->generations) &&
        world->factions && world->faction_records && world->observer_owners && world->observers && world->generations &&
        world->faction_count <= world->faction_map.capacity &&
        world->generation_count && world->generation_count <= (1u << 22) &&
        world->factions <= UINTPTR_MAX - world->faction_map.capacity * sizeof(uint32_t) &&
        world->faction_records <= UINTPTR_MAX - world->faction_count * FACTION_RECORD_STRIDE &&
        world->observer_owners <= UINTPTR_MAX - world->perception_map.capacity * sizeof(uintptr_t) &&
        world->observers <= UINTPTR_MAX - world->perception_map.capacity * OBSERVER_STRIDE &&
        world->generations <= UINTPTR_MAX - world->generation_count;
}

typedef enum { ENTITY_UNAVAILABLE, ENTITY_REPLACED, ENTITY_PRESENT } Identity;

static Identity lookup(const World *world, uint32_t entity, Descriptor *out)
{
    const uint32_t slot = entity & UINT32_C(0x3fffff);
    uint8_t generation;
    if (!valid_id(entity) || slot >= world->generation_count) return ENTITY_REPLACED;
    if (!read_at(world->generations + slot, &generation, sizeof generation)) return ENTITY_UNAVAILABLE;
    if (generation != ((entity >> 22) & 0xffu)) return ENTITY_REPLACED;
    const uintptr_t descriptor = (uintptr_t)state.descriptor(entity);
    if (!descriptor) return ENTITY_REPLACED;
    if (!read_at(descriptor, out, sizeof *out)) return ENTITY_UNAVAILABLE;
    if (!out->resource || out->entity != entity) return ENTITY_REPLACED;
    return ENTITY_PRESENT;
}

static uint32_t vanilla_faction(uint64_t resource)
{
    size_t low = 0, high = COUNT(vanilla_ai);
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        if (vanilla_ai[mid].resource == resource) return vanilla_ai[mid].faction;
        if (vanilla_ai[mid].resource < resource) low = mid + 1;
        else high = mid;
    }
    return 0;
}

static bool locate_faction(const World *world, uint32_t entity, Masks *masks)
{
    uint32_t f;
    if (!map_index(&world->faction_map, entity, &f) || f >= world->faction_count) return false;
    masks->faction = world->factions + f * sizeof(uint32_t);
    masks->faction_copy = world->faction_records + f * FACTION_RECORD_STRIDE + FACTION_RECORD_SIDE;
    return read_at(masks->faction, &masks->old_faction, sizeof masks->old_faction) &&
           read_at(masks->faction_copy, &masks->old_faction_copy, sizeof masks->old_faction_copy);
}

static uintptr_t observer_record(const World *world, uint32_t entity)
{
    uint32_t index;
    uintptr_t owner;
    if (!valid_id(entity) || !map_index(&world->perception_map, entity, &index) || index >= OBSERVER_LIMIT ||
        !read_at(world->observer_owners + index * sizeof owner, &owner, sizeof owner) ||
        !owner || owner != (uintptr_t)state.descriptor(entity)) return 0;
    return world->observers + index * OBSERVER_STRIDE;
}

static bool locate_masks(const World *world, uint32_t entity, Masks *masks)
{
    const uintptr_t record = observer_record(world, entity);
    if (!record || !locate_faction(world, entity, masks)) return false;
    masks->observer = record + OBSERVER_ALLIES;
    return read_at(masks->observer, &masks->old_observer, sizeof masks->old_observer);
}

static bool friendly_masks(const Masks *masks)
{
    return masks->old_faction == SUPER_EARTH && masks->old_faction_copy == SUPER_EARTH &&
           masks->old_observer == SUPER_EARTH;
}

static bool super_earth_target(const World *world, uint32_t entity)
{
    Masks masks;
    Descriptor id;
    return valid_id(entity) && locate_faction(world, entity, &masks) &&
           masks.old_faction == SUPER_EARTH && masks.old_faction_copy == SUPER_EARTH &&
           lookup(world, entity, &id) == ENTITY_PRESENT;
}

static bool seaf_soldier(uint64_t resource)
{
    static const uint64_t soldiers[] = {
        UINT64_C(0x75f7e96af7dcd303), UINT64_C(0x6b22ae8e5f669d4f), UINT64_C(0xa00331f24deef2ee),
        UINT64_C(0x548136f66f5c9b5c), UINT64_C(0xbcfc57848f206106), UINT64_C(0x78dabc7344e50234),
        UINT64_C(0x14453b8fcb040099), UINT64_C(0x6fb1e73e00a84329), UINT64_C(0xc47287d738be91c3),
        UINT64_C(0xbfb5c88d557595d8), UINT64_C(0xa6dcc225e1263606)
    };
    for (unsigned i = 0; i < COUNT(soldiers); ++i)
        if (resource == soldiers[i]) return true;
    return false;
}

static bool root_position(const Descriptor *id, float position[3])
{
    if (!valid_id(id->unit) || !state.unit(id->unit)) return false;
    return read_at((uintptr_t)state.position(id->unit, 0), position, 3 * sizeof(float)) &&
           valid_position(position);
}

static bool controls(uint32_t entity)
{
    for (unsigned i = 0; i < state.controlled_count; ++i)
        if (state.controlled[i].entity == entity) return true;
    return false;
}

static bool acquire_candidate(const World *world, uint32_t entity, const float center[3],
                              Candidate *candidate, Masks *masks)
{
    if (controls(entity) || lookup(world, entity, &candidate->id) != ENTITY_PRESENT ||
        !(candidate->id.flags & 1u)) return false;
    const uint32_t faction = vanilla_faction(candidate->id.resource);
    if (!faction || !locate_masks(world, entity, masks) || masks->old_faction != faction ||
        masks->old_faction_copy != faction ||
        !masks->old_observer || (masks->old_observer & SUPER_EARTH) ||
        !state.target(NULL, entity, NULL) || state.dead(world->health, entity) ||
        !root_position(&candidate->id, candidate->position)) return false;
    candidate->distance = distance_squared(center, candidate->position);
    return true;
}

static bool writable_word(uintptr_t address)
{
    MEMORY_BASIC_INFORMATION page;
    if (!address || address % _Alignof(LONG) ||
        !VirtualQuery((const void *)address, &page, sizeof page) ||
        page.State != MEM_COMMIT || (page.Protect & PAGE_GUARD)) return false;
    const DWORD protection = page.Protect & 0xffu;
    return protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
           protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
}

static bool exchange_word(uintptr_t address, uint32_t expected, uint32_t value)
{
    return InterlockedCompareExchange((volatile LONG *)address, (LONG)value, (LONG)expected) == (LONG)expected;
}

typedef struct { uintptr_t address; uint32_t original; } Word;
typedef struct {
    bool (*writable)(uintptr_t);
    bool (*exchange)(uintptr_t, uint32_t, uint32_t);
} WordIo;
static const WordIo engine_words = {writable_word, exchange_word};

typedef struct { uint32_t target, data[17], live, senses; } SenseEntry;
typedef struct { uint32_t count; SenseEntry entries[SENSE_LIMIT]; } SenseGroup;
static const unsigned sense_counts[] = {0x310, 0x818, 0xd20};
enum { FIXED_SENSE_ENTRIES = 0x1228, FIXED_SENSE_COUNT = 3 };
_Static_assert(sizeof(SenseEntry) == 0x50 && offsetof(SenseEntry, senses) == 0x4c, "sense entry layout");
_Static_assert(FIXED_SENSE_ENTRIES + FIXED_SENSE_COUNT * sizeof(SenseEntry) <= OBSERVER_ALLIES,
               "sense entries end before ally mask");

static bool observer_storage_current(const World *world, uint32_t entity, uintptr_t record)
{
    EntityMap map;
    uintptr_t owners, records;
    return read_map(world->perception + PERCEPTION_MAP, &map) && same_map(&map, &world->perception_map) &&
           read_at(world->perception + PERCEPTION_OWNERS, &owners, sizeof owners) && owners == world->observer_owners &&
           read_at(world->perception + offsetof(HfPerceptionManager, records), &records, sizeof records) &&
           records == world->observers && observer_record(world, entity) == record;
}

static bool clear_sense(const World *world, uint32_t entity, uintptr_t record, unsigned group,
                        unsigned index, const SenseGroup *snapshot, const WordIo *io)
{
    const bool counted = group < COUNT(sense_counts);
    const unsigned offset = counted ? sense_counts[group] + 8 : FIXED_SENSE_ENTRIES;
    const uintptr_t entry = record + offset + index * sizeof(SenseEntry);
    const uintptr_t senses = entry + offsetof(SenseEntry, senses);
    const SenseEntry *saved = &snapshot->entries[index];
    SenseEntry current;
    uint32_t count;
    if (!io->writable(senses) || !observer_storage_current(world, entity, record) ||
        (counted && (!read_at(record + sense_counts[group], &count, sizeof count) || count != snapshot->count)) ||
        !read_at(entry, &current, sizeof current) || current.target != saved->target ||
        current.live != saved->live || current.senses != saved->senses) return false;
    return io->exchange(senses, saved->senses, 0);
}

/* The native proximity pass can repopulate sense bits. Filter at its update boundary and
 * leave IDs, timestamps, occupancy and list sizes to the engine. No cache write is part of rollback. */
static unsigned refresh_observer(const World *world, uint32_t entity, bool converted, const WordIo *io,
                                 unsigned *seen)
{
    const uintptr_t record = observer_record(world, entity);
    if (!record) return 0;
    SenseGroup groups[COUNT(sense_counts) + 1];
    for (unsigned i = 0; i < COUNT(groups); ++i) {
        SenseGroup *group = &groups[i];
        unsigned offset = FIXED_SENSE_ENTRIES;
        group->count = FIXED_SENSE_COUNT;
        if (i < COUNT(sense_counts)) {
            offset = sense_counts[i] + 8;
            if (!read_at(record + sense_counts[i], &group->count, sizeof group->count) || group->count > SENSE_LIMIT)
                return 0;
        }
        if (group->count && !read_at(record + offset, group->entries, group->count * sizeof(SenseEntry))) return 0;
    }
    unsigned cleared = 0;
    for (unsigned i = 0; i < COUNT(groups); ++i) {
        const SenseGroup *group = &groups[i];
        for (unsigned j = 0; j < group->count; ++j) {
            const SenseEntry *entry = &group->entries[j];
            if (!entry->senses || (i == COUNT(sense_counts) && !entry->live) ||
                entry->target == entity || (!converted && !controls(entry->target)) ||
                !super_earth_target(world, entry->target)) continue;
            ++*seen;
            if (io && clear_sense(world, entity, record, i, j, group, io)) ++cleared;
        }
    }
    return cleared;
}

typedef struct { uintptr_t owner, record; } Behaviour;
typedef struct { uint32_t target, previous; uint8_t assigned; } BehaviourTarget;

static bool behaviour_record(uint32_t entity, Behaviour *behaviour)
{
    const uintptr_t manager = (uintptr_t)hf_global_BehaviourManager(state.mod);
    EntityMap map;
    uint32_t index, capacity, counts[3], record_entity;
    uintptr_t owners, owner, records;
    if (!manager || !read_map(manager + 0x40, &map) ||
        !read_at(manager + 0x20, &capacity, sizeof capacity) || capacity > 8192 ||
        !read_at(manager + 0x2c, counts, sizeof counts) || counts[0] > capacity ||
        counts[1] > counts[0] || counts[2] > counts[1] ||
        !map_index(&map, entity, &index) || index >= counts[1] ||
        !read_at(manager + offsetof(HfBehaviourManager, handles), &owners, sizeof owners) ||
        !read_at(manager + offsetof(HfBehaviourManager, records), &records, sizeof records) ||
        !owners || owners > UINTPTR_MAX - capacity * sizeof owner || !records ||
        records > UINTPTR_MAX - capacity * 0x1f8 ||
        !read_at(owners + index * sizeof owner, &owner, sizeof owner) ||
        !owner || owner != (uintptr_t)state.descriptor(entity)) return false;
    const uintptr_t record = records + index * 0x1f8;
    if (!read_at(record + 0x68, &record_entity, sizeof record_entity) || record_entity != entity) return false;
    *behaviour = (Behaviour){owner, record};
    return true;
}

static bool behaviour_target(const Behaviour *behaviour, BehaviourTarget *target)
{
    return read_at(behaviour->record + 0x18, &target->target, sizeof target->target) &&
           read_at(behaviour->record + 0x70, &target->previous, sizeof target->previous) &&
           read_at(behaviour->record + 0x78, &target->assigned, sizeof target->assigned);
}

static const uint8_t target_reset_pin[] = {
    0x8b, 0x05, 0x49, 0x45, 0xfd, 0x02, 0x41, 0x89, 0x40, 0x10, 0x45, 0x33, 0xc0, 0x48, 0x8b, 0x41,
    0x08, 0x44, 0x89, 0x40, 0x58, 0x48, 0x8b, 0x41, 0x08, 0x44, 0x88, 0x40, 0x70, 0x48, 0x8b, 0x49,
    0x08, 0x8b, 0x05, 0x28, 0x45, 0xfd, 0x02, 0x89, 0x41, 0x68, 0x49, 0x8b, 0xcb, 0x48, 0x8b, 0x5c,
    0x24, 0x20, 0x48, 0x8b, 0x6c, 0x24, 0x28, 0x48, 0x8b, 0x74, 0x24, 0x30, 0x48, 0x8b, 0x7c, 0x24,
    0x38, 0x41, 0x5f, 0x41, 0x5e, 0x41, 0x5d, 0xe9, 0x73, 0xfc, 0xff, 0xff
};

static bool verify_target_reset(uintptr_t setter)
{
    static const uint8_t branch[] = {0x48, 0x85, 0xd2, 0x0f, 0x84, 0xc7, 0x01, 0x00, 0x00};
    static const uint8_t invalid_branch[] = {
        0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48,
        0x8b, 0x59, 0x08, 0x48, 0x8b, 0xf1, 0x8b, 0x05, 0x74, 0x48, 0xfd, 0x02, 0x39, 0x43, 0x10, 0x74, 0x6e
    };
    uint8_t bytes[sizeof target_reset_pin];
    return setter > 0x150 && setter <= UINTPTR_MAX - (TARGET_INVALID - TARGET_SETTER) &&
           read_at(setter + 0x21, bytes, sizeof branch) && !memcmp(bytes, branch, sizeof branch) &&
           read_at(setter - 0x150, bytes, sizeof invalid_branch) && !memcmp(bytes, invalid_branch, sizeof invalid_branch) &&
           read_at(setter + 0x1f1, bytes, sizeof bytes) && !memcmp(bytes, target_reset_pin, sizeof bytes);
}

/* The shared 80-byte target is installed with a second entity ID and assignment bit.
 * Require that live shape and the checked native NULL path before asking the engine to clear it. */
static bool reset_behaviour_target(uint32_t entity, const Behaviour *before, const BehaviourTarget *target)
{
    Behaviour after;
    BehaviourTarget current;
    uint32_t invalid;
    if (!state.set_target || target->assigned != 1 || target->previous != target->target ||
        !read_at(state.invalid_target_word, &invalid, sizeof invalid) || target->target == invalid ||
        !writable_word(before->record + 0x18) || !writable_word(before->record + 0x28) ||
        !writable_word(before->record + 0x60) || !writable_word(before->record + 0x70) ||
        !writable_word(before->record + 0x74) || !writable_word(before->record + 0x78) ||
        !behaviour_record(entity, &after) || before->owner != after.owner || before->record != after.record ||
        !behaviour_target(&after, &current) || current.target != target->target ||
        current.previous != target->previous || current.assigned != target->assigned) return false;
    struct { void *entity, *state; } ctx = {(void *)after.owner, (void *)(after.record + 8)};
    state.set_target(&ctx, NULL);
    return behaviour_target(&after, &current) && current.target == invalid &&
           current.previous == invalid && current.assigned == 0;
}

static bool clear_behaviour_target(const World *world, const Descriptor *id, bool converted)
{
    Behaviour behaviour;
    BehaviourTarget target;
    return state.set_target && (id->flags & 1u) && behaviour_record(id->entity, &behaviour) &&
           behaviour_target(&behaviour, &target) && target.target != id->entity &&
           (converted || controls(target.target)) && super_earth_target(world, target.target) &&
           reset_behaviour_target(id->entity, &behaviour, &target);
}

static void log_watcher(const World *world, uint32_t entity, const Masks *masks, const char *phase,
                        unsigned seen, unsigned cleared, bool released)
{
    if (state.watcher_logs >= 24) return;
    ++state.watcher_logs;
    uint32_t stage = 0;
    Behaviour behaviour;
    BehaviourTarget target = {0};
    const bool have_behaviour = behaviour_record(entity, &behaviour) &&
        read_at(behaviour.record + 8, &stage, sizeof stage) && behaviour_target(&behaviour, &target);
    state.api->log(state.mod, "stage=dmc.watcher phase=%s entity=%u faction=0x%x copy=0x%x ally=0x%x "
                   "behaviour=%u state=%u target=%u previous=%u assigned=%u target_friendly=%u "
                   "friendly_senses=%u cleared=%u released=%u released_total=%u",
                   phase, entity, masks->old_faction, masks->old_faction_copy, masks->old_observer,
                   (unsigned)have_behaviour, stage, target.target, target.previous, (unsigned)target.assigned,
                   (unsigned)super_earth_target(world, target.target), seen, cleared, (unsigned)released, state.watcher_releases);
}

static bool tracked_identity(const World *world, const Descriptor *tracked, Masks *masks)
{
    Descriptor current;
    return lookup(world, tracked->entity, &current) == ENTITY_PRESENT && same_identity(tracked, &current) &&
           (current.flags & 1u) && locate_masks(world, tracked->entity, masks) && friendly_masks(masks);
}

static void refresh_friendly_senses(const World *world, uint64_t now, const WordIo *io)
{
    const bool sample = now >= state.watcher_due;
    if (sample) state.watcher_due = now + 1000;
    for (unsigned i = 0; i < state.controlled_count; ++i) {
        const Descriptor *tracked = &state.controlled[i];
        Masks masks;
        if (!tracked_identity(world, tracked, &masks)) continue;
        unsigned seen = 0;
        const unsigned cleared = refresh_observer(world, tracked->entity, true, io, &seen);
        const bool released = clear_behaviour_target(world, tracked, true);
        if (tracked->resource == HF_ENTITY_WATCHER) {
            state.watcher_releases += released;
            if (sample) log_watcher(world, tracked->entity, &masks, "update", seen, cleared, released);
        }
    }

    const uint32_t capacity = world->faction_map.capacity;
    const uint32_t cursor = state.ally_scan_cursor < capacity ? state.ally_scan_cursor : 0;
    const unsigned remaining = capacity - cursor;
    const unsigned length = remaining < ALLY_SCAN_BATCH ? remaining : ALLY_SCAN_BATCH;
    Bucket buckets[ALLY_SCAN_BATCH];
    state.ally_scan_cursor = length == remaining ? 0 : cursor + length;
    if (!read_at(world->faction_map.buckets + cursor * sizeof(Bucket), buckets, length * sizeof(Bucket))) return;
    for (unsigned i = 0; i < length; ++i) {
        const Bucket *bucket = &buckets[i];
        if (!valid_id(bucket->entity) || bucket->entity == world->faction_map.empty ||
            bucket->index >= world->faction_count || controls(bucket->entity)) continue;
        uint32_t side;
        if (!read_at(world->factions + bucket->index * sizeof side, &side, sizeof side) || side != SUPER_EARTH) continue;
        Descriptor id;
        if (lookup(world, bucket->entity, &id) != ENTITY_PRESENT) continue;
        Masks masks;
        if (!locate_faction(world, id.entity, &masks) || masks.old_faction != SUPER_EARTH ||
            masks.old_faction_copy != SUPER_EARTH) continue;
        const uintptr_t record = observer_record(world, id.entity);
        uint32_t allies = 0;
        const bool have_observer = record && read_at(record + OBSERVER_ALLIES, &allies, sizeof allies);
        const unsigned kind = id.resource == HELLDIVER ? 1u : seaf_soldier(id.resource) ? 2u :
                              id.resource == HF_ENTITY_GATLING_SENTRY ? 4u : 0u;
        if (kind && !(state.side_samples & kind)) {
            state.side_samples |= kind;
            state.api->log(state.mod, "stage=dmc.side kind=%u entity=%u resource=%llx faction=0x%x copy=0x%x observer=%u ally=0x%x",
                           kind, id.entity, (unsigned long long)id.resource, masks.old_faction, masks.old_faction_copy,
                           (unsigned)have_observer, allies);
        }
        if (allies & SUPER_EARTH) {
            unsigned seen = 0;
            refresh_observer(world, id.entity, false, io, &seen);
            if (id.resource != HELLDIVER) clear_behaviour_target(world, &id, false);
        }
    }
}

static Word transaction_word(const Transaction *tx, unsigned index)
{
    const Masks *m = &tx->targets[index / MASK_WORDS].masks;
    const Word words[] = {{m->faction, m->old_faction}, {m->faction_copy, m->old_faction_copy},
                          {m->observer, m->old_observer}};
    return words[index % MASK_WORDS];
}

/* Commit and read back on the game thread. Each CAS is atomic. Undo touches
 * only words this transaction wrote, using our replacement as the CAS guard. */
static void undo_transaction(Transaction *tx, const WordIo *io)
{
    for (unsigned i = tx->count * MASK_WORDS; i-- > 0;) {
        const unsigned bit = 1u << i;
        if (!(tx->written & bit)) continue;
        const Word word = transaction_word(tx, i);
        uint32_t value;
        if (!read_at(word.address, &value, sizeof value)) continue;
        if (value == SUPER_EARTH) {
            if (!io->writable(word.address) ||
                !io->exchange(word.address, SUPER_EARTH, word.original) ||
                !read_at(word.address, &value, sizeof value) || value == SUPER_EARTH) continue;
        }
        tx->written &= ~bit;
    }
}

static bool commit_transaction(Transaction *tx, const WordIo *io)
{
    const unsigned words = tx->count * MASK_WORDS;
    for (unsigned i = 0; i < words; ++i) {
        const Word word = transaction_word(tx, i);
        uint32_t current;
        if (!io->writable(word.address) ||
            !read_at(word.address, &current, sizeof current) || current != word.original) return false;
        for (unsigned j = 0; j < i; ++j)
            if (word.address == transaction_word(tx, j).address) return false;
    }
    for (unsigned i = 0; i < words; ++i) {
        const Word word = transaction_word(tx, i);
        if (!io->exchange(word.address, word.original, SUPER_EARTH)) {
            undo_transaction(tx, io);
            return false;
        }
        tx->written |= 1u << i;
    }
    for (unsigned i = 0; i < words; ++i) {
        uint32_t result;
        if (!read_at(transaction_word(tx, i).address, &result, sizeof result) || result != SUPER_EARTH) {
            undo_transaction(tx, io);
            return false;
        }
    }
    return true;
}

static void repair_transaction(const World *world)
{
    Transaction *tx = &state.repair;
    if (!tx->written || tx->attempts >= ROLLBACK_ATTEMPTS) return;
    ++tx->attempts;
    unsigned suspended = 0;
    for (unsigned i = 0; i < tx->count; ++i) {
        const unsigned bits = ((1u << MASK_WORDS) - 1) << (MASK_WORDS * i);
        if (!(tx->written & bits)) continue;
        const Conversion *conversion = &tx->targets[i];
        Descriptor id;
        Masks current;
        const Identity status = lookup(world, conversion->id.entity, &id);
        if (status == ENTITY_REPLACED || (status == ENTITY_PRESENT && !same_identity(&id, &conversion->id))) {
            tx->written &= ~bits;
        } else if (status != ENTITY_PRESENT || !(id.flags & 1u) || !locate_masks(world, id.entity, &current) ||
                   current.faction != conversion->masks.faction || current.faction_copy != conversion->masks.faction_copy ||
                   current.observer != conversion->masks.observer) {
            suspended |= tx->written & bits;
        }
    }
    tx->written &= ~suspended;
    undo_transaction(tx, &engine_words);
    tx->written |= suspended;
    if (tx->written && tx->attempts == ROLLBACK_ATTEMPTS) {
        state.disabled = true;
        state.api->log(state.mod, "stage=dmc.convert status=rollback_unconfirmed");
    }
}

static void queue_pulse(const float p[3], uint64_t now)
{
    if (state.frame.pulse_count == PULSE_LIMIT) return;
    const unsigned index = state.frame.pulse_count++;
    DmcPulse *pulse = &state.frame.pulses[index];
    pulse->serial = ++state.pulse_serial;
    memcpy(pulse->position, p, sizeof pulse->position);
    state.pulse_time[index] = now;
}

static void discard_pulses(unsigned count)
{
    if (!count) return;
    state.frame.pulse_count -= count;
    memmove(state.frame.pulses, state.frame.pulses + count,
            state.frame.pulse_count * sizeof(DmcPulse));
    memmove(state.pulse_time, state.pulse_time + count,
            state.frame.pulse_count * sizeof(uint64_t));
}

static void log_grenade(const char *status, unsigned converted)
{
    if (state.grenade_logs >= GRENADE_LOG_LIMIT) return;
    ++state.grenade_logs;
    state.api->log(state.mod, "stage=dmc.grenade status=%s converted=%u living=%u",
                   status, converted, state.controlled_count);
}

static void finish_grenade(const char *status)
{
    log_grenade(status, state.scan.converted);
    --state.pending_count;
    memmove(state.pending, state.pending + 1, state.pending_count * sizeof(Grenade));
    memset(&state.scan, 0, offsetof(Scan, candidates));
}

static int nearest_first(const void *a, const void *b)
{
    const Candidate *left = a, *right = b;
    if (left->distance < right->distance) return -1;
    if (left->distance > right->distance) return 1;
    return (left->id.entity > right->id.entity) - (left->id.entity < right->id.entity);
}

static bool scout_resource(uint64_t resource)
{
    return resource == SCOUT_WALKER || resource == SCOUT_RIDER;
}

static bool scout_pair(const Candidate *a, const Candidate *b)
{
    const Candidate *walker = a->id.resource == SCOUT_WALKER ? a : b;
    const Candidate *rider = walker == a ? b : a;
    if (walker->id.resource != SCOUT_WALKER || rider->id.resource != SCOUT_RIDER) return false;
    const float x = rider->position[0] - walker->position[0];
    const float y = rider->position[1] - walker->position[1];
    const float z = rider->position[2] - walker->position[2];
    return x*x + y*y <= 1.75f * 1.75f && z >= 0.6f && z <= 3.5f;
}

/* Returns the unique geometric match, -1 for none, or -2 for ambiguity.
 * The reciprocal check prevents a rider from claiming two neighboring walkers. */
static int partner(const Scan *scan, size_t index)
{
    int found = -1;
    for (size_t i = 0; i < scan->count; ++i) {
        if (i == index || !scout_pair(&scan->candidates[index], &scan->candidates[i])) continue;
        if (found >= 0) return -2;
        found = (int)i;
    }
    return found;
}

typedef enum { CONVERSION_SKIP, CONVERSION_RETRY, CONVERSION_OK } ConversionResult;

static ConversionResult convert_group(const World *world, const Grenade *grenade, const Scan *scan,
                                      size_t index, unsigned slots, unsigned *converted, const WordIo *io)
{
    const Candidate *first = &scan->candidates[index];
    int paired = -1;
    if (scout_resource(first->id.resource)) {
        paired = partner(scan, index);
        if (paired == -2 || (first->id.resource == SCOUT_WALKER && paired < 0) ||
            (paired >= 0 && (slots < 2 || partner(scan, (size_t)paired) != (int)index))) return CONVERSION_SKIP;
    }
    const Candidate *chosen[2] = {first, paired >= 0 ? &scan->candidates[paired] : NULL};
    Candidate current[2];
    Transaction tx = {.count = paired >= 0 ? 2u : 1u};
    for (unsigned i = 0; i < tx.count; ++i) {
        if (!acquire_candidate(world, chosen[i]->id.entity, grenade->position, &current[i], &tx.targets[i].masks) ||
            !same_identity(&current[i].id, &chosen[i]->id)) return CONVERSION_SKIP;
        tx.targets[i].id = current[i].id;
    }
    if (current[0].distance > GRENADE_RADIUS_SQUARED ||
        (tx.count == 2 && !scout_pair(&current[0], &current[1]))) return CONVERSION_SKIP;
    const bool watcher = current[0].id.resource == HF_ENTITY_WATCHER;
    if (watcher && state.watcher_logs < 24) {
        unsigned seen = 0;
        refresh_observer(world, current[0].id.entity, true, NULL, &seen);
        log_watcher(world, current[0].id.entity, &tx.targets[0].masks, "before", seen, 0, false);
    }
    if (!commit_transaction(&tx, io)) {
        if (tx.written) state.repair = tx;
        return CONVERSION_RETRY;
    }
    for (unsigned i = 0; i < tx.count; ++i)
        state.controlled[state.controlled_count++] = current[i].id;
    if (watcher) {
        state.watcher_due = 0;
        Masks masks;
        if (locate_masks(world, current[0].id.entity, &masks))
            log_watcher(world, current[0].id.entity, &masks, "committed", 0, 0, false);
    }
    *converted = tx.count;
    return CONVERSION_OK;
}

static void process_grenade(const World *world, const WordIo *io)
{
    if (!state.pending_count || state.repair.written || state.disabled) return;
    if (state.controlled_count == TRACK_LIMIT) {
        finish_grenade("complete");
        return;
    }
    const Grenade *grenade = &state.pending[0];
    Scan *scan = &state.scan;
    if (!same_map(&scan->map, &world->faction_map)) {
        scan->map = world->faction_map;
        scan->count = scan->cursor = scan->next = scan->attempts = 0;
        scan->sorted = false;
    }
    if (scan->cursor < scan->map.capacity) {
        Bucket buckets[SCAN_BATCH];
        const size_t left = scan->map.capacity - scan->cursor;
        const size_t count = left < COUNT(buckets) ? left : COUNT(buckets);
        if (!read_at(scan->map.buckets + scan->cursor * sizeof(Bucket), buckets, count * sizeof(Bucket))) {
            finish_grenade("faction_map_unreadable");
            return;
        }
        LARGE_INTEGER start, frequency;
        const bool timed = QueryPerformanceFrequency(&frequency) && QueryPerformanceCounter(&start);
        for (size_t i = 0; i < count; ++i) {
            if (i && i % 16 == 0 && timed) {
                LARGE_INTEGER current;
                if (QueryPerformanceCounter(&current) && current.QuadPart - start.QuadPart >= frequency.QuadPart / 1000)
                    return;
            }
            ++scan->cursor;
            const Bucket b = buckets[i];
            if (b.entity == scan->map.empty || b.index >= scan->map.capacity) continue;
            Candidate candidate;
            Masks masks;
            if (!acquire_candidate(world, b.entity, grenade->position, &candidate, &masks) ||
                masks.faction != world->factions + b.index * sizeof(uint32_t)) continue;
            /* Include Scouts outside the radius so both sides of a match can
             * be checked for ambiguity. Only hits within the radius start conversion. */
            if (candidate.distance <= GRENADE_RADIUS_SQUARED || scout_resource(candidate.id.resource))
                scan->candidates[scan->count++] = candidate;
        }
        if (scan->cursor < scan->map.capacity) return;
    }
    if (!scan->sorted) {
        qsort(scan->candidates, scan->count, sizeof(Candidate), nearest_first);
        scan->sorted = true;
    }
    /* Recheck before each write. Bound the number of work items even in a
     * dense scan whose nearest set churns or whose pages become unwritable. */
    for (unsigned work = 0; work < CONVERT_BATCH; ++work) {
        const unsigned slots = TRACK_LIMIT - state.controlled_count;
        if (!slots || scan->next == scan->count ||
            scan->candidates[scan->next].distance > GRENADE_RADIUS_SQUARED) {
            finish_grenade("complete");
            return;
        }
        unsigned converted = 0;
        const ConversionResult result = convert_group(world, grenade, scan, scan->next, slots, &converted, io);
        if (result == CONVERSION_RETRY && ++scan->attempts < WRITE_ATTEMPTS) return;
        if (result == CONVERSION_OK) scan->converted += converted;
        ++scan->next;
        scan->attempts = 0;
        if (state.repair.written) return;
    }
}

static void update_markers(const World *world)
{
    unsigned keep = 0;
    state.frame.marker_count = 0;
    for (unsigned i = 0; i < state.controlled_count; ++i) {
        const Descriptor tracked = state.controlled[i];
        Descriptor current;
        const Identity status = lookup(world, tracked.entity, &current);
        if (status == ENTITY_REPLACED ||
            (status == ENTITY_PRESENT && (!same_identity(&tracked, &current) || state.dead(world->health, current.entity))))
            continue;
        Masks masks;
        const bool readable = status == ENTITY_PRESENT && locate_masks(world, current.entity, &masks);
        if (readable && !friendly_masks(&masks)) {
            if (tracked.resource == HF_ENTITY_WATCHER) log_watcher(world, current.entity, &masks, "mask_drift", 0, 0, false);
            continue;
        }
        state.controlled[keep++] = tracked;
        if (!readable || !(current.flags & 1u)) continue;
        DmcMarker marker = {.entity = current.entity, .resource = current.resource};
        if (root_position(&current, marker.position)) state.frame.markers[state.frame.marker_count++] = marker;
    }
    state.controlled_count = keep;
}

static bool game_thread(void)
{
    return atomic_load_explicit(&state.thread, memory_order_relaxed) == GetCurrentThreadId();
}

static bool authoritative(void)
{
    HfSession session = {.role = UINT32_MAX};
    if (state.api->game_state(state.mod) != HF_STATE_MISSION) return false;
    state.api->session(state.mod, &session);
    return session.role == HF_SESSION_SOLO || session.role == HF_SESSION_HOST;
}

#include "despawn.h"

static void service_target_reset(uint64_t now)
{
    if (state.set_target || now < state.target_retry || state.target_attempts >= TARGET_RETRY_LIMIT) return;
    state.target_retry = now + TARGET_RETRY_MS;
    const uintptr_t setter = (uintptr_t)hf_fn_BehaviourSetTarget(state.mod);
    size_t size = 0;
    const uintptr_t base = state.api->module_base ? state.api->module_base("game.dll", &size) : 0;
    uint32_t invalid;
    if (base && size == 0x4744000 && base <= UINTPTR_MAX - size && setter == base + TARGET_SETTER &&
        verify_target_reset(setter) && read_at(base + TARGET_INVALID, &invalid, sizeof invalid)) {
        state.set_target = (HfFn_BehaviourSetTarget)setter;
        state.invalid_target_word = base + TARGET_INVALID;
        state.api->log(state.mod, "stage=dmc.init status=target_reset_verified");
    } else if (++state.target_attempts == TARGET_RETRY_LIMIT) {
        state.api->log(state.mod, "stage=dmc.init status=target_reset_signature_refused sdk=%u", (unsigned)(setter != 0));
    }
}

static void update_perception(void *manager, float dt)
{
    state.perception_update(manager, dt);
    if (!game_thread() || !state.authoritative || !state.controlled_count || !authoritative()) return;
    World world;
    if (world_snapshot(&world) && world.perception == (uintptr_t)manager)
        refresh_friendly_senses(&world, GetTickCount64(), &engine_words);
}

static uint32_t damage_entity(uint32_t network)
{
    return network && network < 0x7fffu ? state.api->entity_of_network(state.mod, network) : 0;
}

static bool mounted_child(const World *world, uint32_t parent, uint32_t child)
{
    const uintptr_t manager = (uintptr_t)hf_global_MountManager(state.mod);
    EntityMap map;
    uint32_t index, children[6];
    uintptr_t records;
    Descriptor id;
    if (!manager || lookup(world, child, &id) != ENTITY_PRESENT ||
        !read_map(manager + 0x20, &map) || !map_index(&map, parent, &index) ||
        !read_at(manager + offsetof(HfMountManager, records), &records, sizeof records) ||
        !records || records > UINTPTR_MAX - map.capacity * sizeof children ||
        !read_at(records + index * sizeof children, children, sizeof children)) return false;
    for (unsigned i = 0; i < 5; ++i)
        if (children[i] == child) return true;
    return false;
}

static bool friendly_seaf(const World *world, uint32_t entity)
{
    Descriptor id;
    return lookup(world, entity, &id) == ENTITY_PRESENT && seaf_soldier(id.resource) &&
           super_earth_target(world, entity);
}

/* The damage queue still receives shots or abilities started before the side change.
 * Attribute hits by current entity identity, including a Watcher's owned mount. */
static void on_damage_pre(HfMod *mod, HfDamagePreEvent *event, void *user)
{
    (void)mod;
    (void)user;
    const HfDamageEvent *hit = &event->damage;
    if (event->cancel || hit->amount <= 0 || !game_thread() || !state.controlled_count ||
        !state.authoritative || !authoritative()) return;
    const uint32_t dealer = damage_entity(hit->dealer), owner = damage_entity(hit->owner);
    if (!valid_id(dealer) && !valid_id(owner)) return;
    World world;
    if (!world_snapshot(&world) || !super_earth_target(&world, hit->target)) return;
    for (unsigned i = 0; i < state.controlled_count; ++i) {
        const Descriptor *tracked = &state.controlled[i];
        const uint32_t entity = tracked->entity;
        const bool watcher = tracked->resource == HF_ENTITY_WATCHER;
        const bool aimed_at_controlled = hit->target == entity;
        const bool dealt_by_controlled = dealer == entity || owner == entity;
        Masks masks;
        if (aimed_at_controlled) {
            if (dealt_by_controlled || (!friendly_seaf(&world, dealer) && !friendly_seaf(&world, owner)) ||
                !tracked_identity(&world, tracked, &masks)) continue;
        } else if ((!dealt_by_controlled && !watcher) || !tracked_identity(&world, tracked, &masks) ||
                   (!dealt_by_controlled && !mounted_child(&world, entity, dealer) &&
                    !mounted_child(&world, entity, owner))) continue;
        event->cancel = 1;
        const uint64_t now = GetTickCount64();
        if (watcher && !aimed_at_controlled && state.watcher_logs < 24 && now >= state.watcher_hit_due) {
            state.watcher_hit_due = now + 1000;
            ++state.watcher_logs;
            state.api->log(state.mod, "stage=dmc.watcher phase=cancel_hit entity=%u target=%u dealer=%u owner=%u kind=%u element=%u amount=%d",
                           entity, hit->target, dealer, owner, hit->kind, hit->element, hit->amount);
        }
        return;
    }
}

static bool hostile_spawn_ability(uint32_t ability)
{
    switch (ability) {
    case 0x125: case 0x167: case 0x1d6: case 0x1d7: case 0xb26:
    case 0x2a7: case 0x2d7: case 0x2e8: case 0x52c: case 0x64b:
    case 0x680: case 0x71a: case 0x73a: case 0x74f: case 0x78a:
    case 333u: /* Impaler tentacles */
    case 463u: /* Commander warriors */
        return true;
    default:
        return false;
    }
}

static uint64_t start_ability(void *manager, uint32_t entity, uint32_t ability, uint32_t mode,
                              float speed, uint64_t s6, uint64_t s7)
{
    if (hostile_spawn_ability(ability) && game_thread() && state.authoritative &&
        controls(entity) && authoritative()) {
        World world;
        Descriptor current;
        Masks masks;
        if (world_snapshot(&world) && lookup(&world, entity, &current) == ENTITY_PRESENT &&
            (current.flags & 1u) && locate_masks(&world, entity, &masks) &&
            friendly_masks(&masks)) {
            for (unsigned i = 0; i < state.controlled_count; ++i)
                if (same_identity(&state.controlled[i], &current)) return 0;
        }
    }
    return state.start_ability(manager, entity, ability, mode, speed, s6, s7);
}

static void enqueue_grenade(const Grenade *grenade)
{
    for (unsigned i = 0; i < state.recent_count; ++i) {
        const Grenade *seen = &state.recent[i];
        const uint64_t updates = grenade->update >= seen->update ? grenade->update - seen->update : seen->update - grenade->update;
        if (grenade->when - seen->when <= GRENADE_DEDUP_MS && updates <= GRENADE_DEDUP_UPDATES &&
            (!grenade->source || !seen->source || grenade->source == seen->source) &&
            distance_squared(grenade->position, seen->position) <= GRENADE_DEDUP_DISTANCE_SQUARED) return;
    }
    if (state.pending_count == GRENADE_LIMIT) {
        log_grenade("queue_full", 0);
        return;
    }
    state.pending[state.pending_count++] = *grenade;
    state.recent[state.recent_next] = *grenade;
    state.recent_next = (state.recent_next + 1) % RECENT_LIMIT;
    if (state.recent_count < RECENT_LIMIT) ++state.recent_count;
    queue_pulse(grenade->position, grenade->when);
}

static void on_explosion(HfMod *mod, const HfExplosionEvent *event, void *user)
{
    (void)mod;
    (void)user;
    if (event->type != HF_EXPLOSION_G23_STUN_DETONATION || !game_thread() ||
        !state.mission || !state.authoritative || state.visual_retiring ||
        state.disabled || !authoritative() || !valid_position(event->position)) return;
    Grenade grenade = {.source = event->source, .update = event->info.update, .when = GetTickCount64()};
    memcpy(grenade.position, event->position, sizeof grenade.position);
    enqueue_grenade(&grenade);
}

typedef struct { uint64_t id, reference; } PackageEntry;

/* The package is proven by the local 25480438 archive index. SDK load_package
 * holds for the whole session, so use the signature-checked request/release
 * pair and keep ownership only for a successful request from an empty key. */
typedef enum { PACKAGE_DEFERRED, PACKAGE_EXISTING, PACKAGE_OWNED } PackageRequest;

static PackageRequest take_package(void)
{
    const uintptr_t system = (uintptr_t)hf_global_PackageSystem(state.mod);
    HfPackageSystem header;
    if (!read_at(system, &header, sizeof header) || !header.map ||
        header.capacity < 16 || header.capacity > 65536 || (header.capacity & (header.capacity - 1)) ||
        (uintptr_t)header.map > UINTPTR_MAX - header.capacity * sizeof(PackageEntry)) return PACKAGE_DEFERRED;
    unsigned used = 0;
    PackageEntry entries[256];
    for (uint32_t at = 0; at < header.capacity;) {
        uint32_t count = header.capacity - at;
        if (count > COUNT(entries)) count = COUNT(entries);
        if (!read_at((uintptr_t)header.map + at * sizeof(PackageEntry),
                     entries, count * sizeof(PackageEntry))) return PACKAGE_DEFERRED;
        for (uint32_t i = 0; i < count; ++i) {
            if (entries[i].id == ILLUMINATE_PACKAGE && entries[i].reference) return PACKAGE_EXISTING;
            used += entries[i].id != 0;
        }
        at += count;
    }
    if (used * 4 >= header.capacity * 3) return PACKAGE_DEFERRED;
    state.request((void *)system, &illuminate_package, 1);
    state.package_owner = system;
    return PACKAGE_OWNED;
}

static void service_package(uint64_t now)
{
    if (now < state.package_due) return;
    state.package_due = now + PACKAGE_INTERVAL;
    if (!state.can_get || !state.request || !state.release) return;
    const bool ready = state.can_get(TYPE_PARTICLES, PULSE_RESOURCE) &&
                       state.can_get(TYPE_PARTICLES, AURA_RESOURCE);
    if (ready != state.visual_ready)
        state.api->log(state.mod, "stage=dmc.package status=%s", ready ? "ready" : "assets_lost");
    state.visual_ready = ready;
    if (!ready && !state.package_owner && state.package_attempts < PACKAGE_ATTEMPTS) {
        const PackageRequest result = take_package();
        ++state.package_attempts;
        if (result == PACKAGE_OWNED) state.api->log(state.mod, "stage=dmc.package status=requested");
        if (result == PACKAGE_DEFERRED && state.package_attempts == PACKAGE_ATTEMPTS)
            state.api->log(state.mod, "stage=dmc.package status=request_unavailable");
    }
}

static bool release_package(void)
{
    if (!state.package_owner) return true;
    const uintptr_t system = (uintptr_t)hf_global_PackageSystem(state.mod);
    if (!system) return false;
    if (system == state.package_owner) {
        state.release((void *)system, &illuminate_package, 1);
        state.api->log(state.mod, "stage=dmc.package status=released");
    }
    state.package_owner = 0;
    return true;
}

static void retire_visuals(void)
{
    state.visual_retiring |= state.visual_reader;
    state.visual_reader = state.visual_ready = false;
    state.frame.flags = state.frame.marker_count = state.frame.pulse_count = 0;
}

static void change_mission(bool active, uint64_t now)
{
    if (state.mission == active) return;
    if (!active) {
        retire_visuals();
        state.authoritative = state.disabled = false;
        state.controlled_count = state.pending_count = state.recent_count = state.recent_next = 0;
        memset(&state.scan, 0, offsetof(Scan, candidates));
        state.repair = (Transaction){0};
    }
    state.mission = active;
    state.grenade_logs = 0;
    state.despawn_logs = 0;
    state.ally_scan_cursor = state.side_samples = state.watcher_logs = state.watcher_releases = 0;
    state.watcher_due = state.watcher_hit_due = 0;
    state.package_attempts = 0;
    state.package_due = now + PACKAGE_DELAY;
}

static void on_state(HfMod *mod, const HfStateEvent *event, void *user)
{
    (void)mod;
    (void)user;
    change_mission(event->to == HF_STATE_MISSION, GetTickCount64());
}

static void on_tick(HfMod *mod, float dt, void *user)
{
    (void)dt;
    (void)user;
    atomic_store_explicit(&state.thread, GetCurrentThreadId(), memory_order_relaxed);
    const uint64_t now = GetTickCount64();
    change_mission(state.api->game_state(mod) == HF_STATE_MISSION, now);
    const bool owns = state.mission && authoritative();
    if (!owns && state.authoritative) {
        retire_visuals();
        state.pending_count = state.recent_count = state.recent_next = 0;
        memset(&state.scan, 0, offsetof(Scan, candidates));
        state.package_attempts = 0;
        state.package_due = now + PACKAGE_DELAY;
    }
    if (state.visual_retiring) {
        state.authoritative = false;
        return;
    }
    if ((!owns || !state.authoritative) && !release_package()) return;
    if (!owns) {
        state.authoritative = false;
        return;
    }
    if (!state.authoritative) {
        if (++state.epoch == 0) ++state.epoch;
        state.pulse_serial = 0;
        state.authoritative = true;
    }
    state.frame.epoch = state.epoch;
    state.frame.flags = 1;
    state.frame.marker_count = 0;
    service_package(now);
    service_target_reset(now);
    if (state.visual_ready) state.frame.flags |= 2;
    unsigned expired = 0;
    while (expired < state.frame.pulse_count && now - state.pulse_time[expired] >= PULSE_TTL) ++expired;
    discard_pulses(expired);
    if (!state.descriptor || !state.unit || !state.position || !state.target || !state.dead) return;
    World world;
    if (!world_snapshot(&world)) return;
    repair_transaction(&world);
    update_markers(&world);
    process_grenade(&world, &engine_words);
}

HF_MOD_EXPORT int democratic_mind_control_frame_v1(DmcFrame *out, uint32_t size)
{
    if (!out || size != sizeof(*out) || !game_thread()) return 0;
    *out = state.frame;
    state.visual_reader |= (state.frame.flags & 3u) == 3u;
    return 1;
}

HF_MOD_EXPORT void democratic_mind_control_visual_ack_v1(uint32_t epoch, uint32_t pulse_serial)
{
    if (!game_thread() || epoch != state.frame.epoch) return;
    if (state.visual_retiring) state.visual_retiring = false;
    unsigned count = 0;
    if (pulse_serial <= state.pulse_serial) {
        while (count < state.frame.pulse_count && state.frame.pulses[count].serial <= pulse_serial) ++count;
        discard_pulses(count);
    }
}

static void game_loaded(HfMod *mod, HfEvent event, void *user)
{
    (void)event;
    (void)user;
    state.descriptor = hf_fn_EntityDescriptor(mod);
    state.unit = hf_fn_UnitFromHandle(mod);
    state.position = hf_fn_UnitNodeWorldPosition(mod);
    state.target = hf_fn_IsValidTarget(mod);
    state.dead = hf_fn_IsDead(mod);
    state.can_get = hf_fn_CanGetResource(mod);
    state.request = hf_fn_RequestPackages(mod);
    state.release = hf_fn_ReleasePackages(mod);
    if (!state.descriptor || !state.unit || !state.position || !state.target || !state.dead)
        state.api->log(mod, "stage=dmc.init status=entity_signature_refused");
    if (!state.can_get || !state.request || !state.release)
        state.api->log(mod, "stage=dmc.init status=package_signature_refused");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi *api, HfMod *mod)
{
    if (!api || !mod || api->version != HF_MOD_SDK_VERSION ||
        api->size < offsetof(HfApi, hook_function) + sizeof api->hook_function ||
        !api->build_id || !api->log || !api->on || !api->subscribe ||
        !api->on_game_thread || !api->game_state || !api->session || !api->read ||
        !api->global || !api->function || !api->hook_function ||
        api->size < offsetof(HfApi, entity_of_network) + sizeof api->entity_of_network || !api->entity_of_network) return 1;
    const char *build = api->build_id();
    if (!build || strcmp(build, "25480438")) return 1;
    state.api = api;
    state.mod = mod;
    if (hf_on_explosion(mod, on_explosion, NULL, 0) ||
        hf_hook_StartAbility(mod, start_ability, &state.start_ability, 0) ||
        hf_hook_PerceptionUpdate(mod, update_perception, &state.perception_update, 0) ||
        hf_on_damage_pre(mod, on_damage_pre, NULL, 0) ||
        hf_on_game_loaded(mod, game_loaded, NULL) || hf_on_state(mod, on_state, NULL, 0) ||
        hf_on_game_thread(mod, on_tick, NULL)) {
        api->log(mod, "stage=dmc.init status=registration_refused");
        return 1;
    }
    if (hf_hook_AiEnemyBudgetDespawnPass(mod, update_despawn_budget, &state.despawn_pass, 0)) {
        state.despawn_guard = GUARD_REFUSED;
        api->log(mod, "stage=dmc.init status=despawn_hook_refused");
    }
    api->log(mod, "stage=dmc.init status=registered trigger=g23");
    return 0;
}
