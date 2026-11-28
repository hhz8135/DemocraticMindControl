#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdio.h>
#include <stdlib.h>

typedef struct lua_State lua_State;

enum { LUA_GLOBALSINDEX = -10002, MAX_SOURCE_BYTES = 1024 * 1024 };

typedef struct {
    char *bytes;
    size_t size;
} Source;

static Source read_source(const wchar_t *path)
{
    Source source = {0};
    FILE *file = _wfopen(path, L"rb");
    if (!file) return source;
    if (fseek(file, 0, SEEK_END) == 0) {
        const long bytes = ftell(file);
        if (bytes > 0 && bytes <= MAX_SOURCE_BYTES && fseek(file, 0, SEEK_SET) == 0) {
            char *buffer = malloc((size_t)bytes);
            if (buffer && fread(buffer, 1, (size_t)bytes, file) == (size_t)bytes) {
                source = (Source){buffer, (size_t)bytes};
            } else {
                free(buffer);
            }
        }
    }
    fclose(file);
    return source;
}

static char *utf8_path(const wchar_t *path)
{
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, NULL, 0, NULL, NULL);
    if (bytes <= 0) return NULL;
    char *buffer = malloc((size_t)bytes);
    if (!buffer || WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, -1, buffer, bytes, NULL, NULL) != bytes) {
        free(buffer);
        return NULL;
    }
    return buffer;
}

static int run_lua(HMODULE dll, Source addon, Source fixture, const char *addon_path, const char *dll_path)
{
    lua_State *(*new_state)(void) = (void *)GetProcAddress(dll, "luaL_newstate");
    void (*open_libs)(lua_State *) = (void *)GetProcAddress(dll, "luaL_openlibs");
    void (*push_string)(lua_State *, const char *, size_t) = (void *)GetProcAddress(dll, "lua_pushlstring");
    void (*push_c_string)(lua_State *, const char *) = (void *)GetProcAddress(dll, "lua_pushstring");
    void (*set_field)(lua_State *, int, const char *) = (void *)GetProcAddress(dll, "lua_setfield");
    void (*set_top)(lua_State *, int) = (void *)GetProcAddress(dll, "lua_settop");
    int (*load_buffer)(lua_State *, const char *, size_t, const char *) = (void *)GetProcAddress(dll, "luaL_loadbuffer");
    int (*call)(lua_State *, int, int, int) = (void *)GetProcAddress(dll, "lua_pcall");
    const char *(*to_string)(lua_State *, int, size_t *) = (void *)GetProcAddress(dll, "lua_tolstring");
    void (*close)(lua_State *) = (void *)GetProcAddress(dll, "lua_close");
    if (!new_state || !open_libs || !push_string || !push_c_string || !set_field || !set_top || !load_buffer ||
        !call || !to_string || !close) {
        fprintf(stderr, "Game Lua runtime is missing Lua 5.1 exports\n");
        return EXIT_FAILURE;
    }
    lua_State *state = new_state();
    if (!state) {
        fprintf(stderr, "Could not allocate a game Lua state\n");
        return EXIT_FAILURE;
    }
    open_libs(state);
    push_string(state, addon.bytes, addon.size);
    set_field(state, LUA_GLOBALSINDEX, "DMC_ADDON_SOURCE");
    push_c_string(state, addon_path);
    set_field(state, LUA_GLOBALSINDEX, "DMC_ADDON_PATH");
    push_c_string(state, dll_path);
    set_field(state, LUA_GLOBALSINDEX, "DMC_DLL_PATH");

    static const char lua_jit_check[] = "assert(type(jit) == 'table' and type(jit.version) == 'string'); require('ffi')";
    int status = load_buffer(state, lua_jit_check, sizeof lua_jit_check - 1, "@luajit-check.lua");
    if (!status) status = call(state, 0, 0, 0);
    if (!status) status = load_buffer(state, addon.bytes, addon.size, "@democratic_mind_control.lua");
    if (!status) set_top(state, 0);
    if (!status) status = load_buffer(state, fixture.bytes, fixture.size, "@tests/visuals.lua");
    if (!status) status = call(state, 0, 0, 0);
    if (status) {
        const char *message = to_string(state, -1, NULL);
        fprintf(stderr, "LuaJIT regression: %s\n", message ? message : "unknown Lua error");
    }
    close(state);
    return status ? EXIT_FAILURE : EXIT_SUCCESS;
}

int wmain(int argc, wchar_t **argv)
{
    if (argc != 5) {
        fprintf(stderr, "Usage: lua_runner lua51.dll addon.lua visuals.lua democratic_mind_control.dll\n");
        return EXIT_FAILURE;
    }
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) {
        fprintf(stderr, "Could not load the game's lua51.dll (Windows error %lu)\n", GetLastError());
        return EXIT_FAILURE;
    }
    Source addon = read_source(argv[2]);
    Source fixture = read_source(argv[3]);
    char *addon_path = utf8_path(argv[2]);
    char *dll_path = utf8_path(argv[4]);
    int status = EXIT_FAILURE;
    if (addon.bytes && fixture.bytes && addon_path && dll_path) {
        status = run_lua(dll, addon, fixture, addon_path, dll_path);
    } else {
        fprintf(stderr, "Could not read the Lua addon or regression fixture\n");
    }
    free(addon.bytes);
    free(fixture.bytes);
    free(addon_path);
    free(dll_path);
    FreeLibrary(dll);
    return status;
}
