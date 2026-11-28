static struct {
    _Alignas(uintptr_t) uint8_t budget[DESPAWN_ARRAYS + 2 * sizeof(uintptr_t)];
    uintptr_t owners[5];
    DespawnRow rows[5];
    unsigned calls;
    bool expect_mask, reclaim_enemy, trim_unrelated, replace_avatar;
} despawn_test;

static void mock_despawn_pass(void *budget)
{
    assert(budget == despawn_test.budget);
    ++despawn_test.calls;
    assert(despawn_test.rows[0].avatar == (despawn_test.expect_mask ? 0 : handle(1)));
    for (unsigned i = 1; i < COUNT(despawn_test.rows); ++i)
        assert(despawn_test.rows[i].avatar == handle(1));
    if (despawn_test.reclaim_enemy) {
        despawn_test.rows[1].avatar = 0;
        despawn_test.rows[1].flags = 1;
        put_u32(despawn_test.budget + 0x1654, 1);
    }
    if (despawn_test.trim_unrelated)
        put_u32(despawn_test.budget + DESPAWN_COUNT, COUNT(despawn_test.rows) - 1);
    if (despawn_test.replace_avatar) despawn_test.rows[0].avatar = handle(11);
}

static void test_despawn_budget(void)
{
    reset_fixture();
    memset(&despawn_test, 0, sizeof despawn_test);
    for (unsigned i = 2; i <= 6; ++i)
        unit_at(i, bug, SUPER_EARTH, SUPER_EARTH, true, (float)i, 0, 0);
    for (unsigned i = 0; i < COUNT(despawn_test.owners); ++i) {
        despawn_test.owners[i] = (uintptr_t)&descriptors[i + 2];
        despawn_test.rows[i] = (DespawnRow){handle(1), i + 100, i + 10, 0};
    }
    state.controlled[0] = descriptors[2];
    state.controlled[1] = descriptors[4];
    state.controlled[2] = descriptors[5];
    state.controlled[3] = descriptors[6];
    state.controlled_count = 4;
    dead_entities[4] = true;
    generations[5] = 2;
    despawn_test.rows[4].flags = 1;
    put_u32(despawn_test.budget + DESPAWN_COUNT, COUNT(despawn_test.rows));
    put_ptr(despawn_test.budget + DESPAWN_ARRAYS, despawn_test.owners);
    put_ptr(despawn_test.budget + DESPAWN_ARRAYS + sizeof(uintptr_t), despawn_test.rows);
    state.despawn_pass = mock_despawn_pass;

    World world;
    assert(world_snapshot(&world));
    despawn_test.expect_mask = despawn_test.reclaim_enemy = true;
    run_despawn_pass(despawn_test.budget, &world, 0, &fake_words);
    assert(despawn_test.calls == 1 && state.despawn_logs == 1);
    assert(despawn_test.rows[0].avatar == handle(1) && despawn_test.rows[0].score_bits == 100 &&
           despawn_test.rows[0].distance_bits == 10 && !despawn_test.rows[0].flags);
    assert(!despawn_test.rows[1].avatar && despawn_test.rows[1].flags == 1);
    assert(get_u32(despawn_test.budget + DESPAWN_COUNT) == COUNT(despawn_test.rows) &&
           get_u32(despawn_test.budget + 0x1654) == 1);

    despawn_test.rows[1].avatar = handle(1);
    despawn_test.reclaim_enemy = false;
    despawn_test.trim_unrelated = true;
    run_despawn_pass(despawn_test.budget, &world, 0, &fake_words);
    assert(despawn_test.calls == 2 && despawn_test.rows[0].avatar == handle(1) &&
           state.despawn_logs == 2 && get_u32(despawn_test.budget + DESPAWN_COUNT) == 4);

    despawn_test.trim_unrelated = false;
    despawn_test.replace_avatar = true;
    run_despawn_pass(despawn_test.budget, &world, 0, &fake_words);
    assert(despawn_test.calls == 3 && despawn_test.rows[0].avatar == handle(11) &&
           state.despawn_logs == 2 && state.despawn_guard == GUARD_REFUSED);

    despawn_test.rows[0].avatar = handle(1);
    despawn_test.expect_mask = despawn_test.replace_avatar = false;
    put_u32(despawn_test.budget + DESPAWN_COUNT, DESPAWN_ROW_LIMIT + 1);
    run_despawn_pass(despawn_test.budget, &world, 0, &fake_words);
    assert(despawn_test.calls == 4 && despawn_test.rows[0].avatar == handle(1));

    put_u32(despawn_test.budget + DESPAWN_COUNT, COUNT(despawn_test.rows));
    role = HF_SESSION_JOINER;
    update_despawn_budget(despawn_test.budget);
    assert(despawn_test.calls == 5 && despawn_test.rows[0].avatar == handle(1));
}
