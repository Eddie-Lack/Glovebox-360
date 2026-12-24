/* Fuzz target for the scripts' calls (weemitt/src/port/g64lua.c): every function of the table `game`, and math.sin
   and math.cos, with arguments at the edges. The input's bytes choose each call's function and its arguments from a
   list of values: whole numbers at the ends of the game's ranges and past them, floats that aren't numbers,
   infinities, strings, booleans and tables. Each call runs under pcall, so a refused argument ends only that call.
   The calls must refuse what they can't take, and must not reach memory outside the scripts' block or do anything
   that the sanitizers call undefined. The game's side is lua_fuzz.c's. */
#include <stdio.h>

#define LLVMFuzzerTestOneInput lua_fuzz_text_input
#include "lua_fuzz.c"
#undef LLVMFuzzerTestOneInput

static const char head[] =
    "local V = {0, 1, -1, 2, 3, 7, 14, 15, 16, -16, 29, 30, 99, 100, 127, 128, 255, 256, 1000, 1200, 30000, 32768,\n"
    "  65536, 1000000, 1000001, -1000001, 100001, 0.5, -0.5, 0/0, -(0/0), 1/0, -1/0, 1e300, -1e300, 1e-300,\n"
    "  9223372036854775807, -9223372036854775807 - 1, 2^53, 2^63, -2^63, '', 'x', '0', '1e400', 'nan',\n"
    "  'ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ\\n\\n\\n', true, false, {},\n"
    "  {1, 2, 3, 4, 5, 6, 7, 8}, {0/0, 1/0, -1/0, 1e300, 0, 0, 0, 0}, {x = 1}, 'splash', 'garib',\n"
    "  '{3}'}\n"
    "local names = {}\n"
    "for k, f in pairs(game) do if type(f) == 'function' then names[#names + 1] = k end end\n"
    "table.sort(names)\n"
    "names[#names + 1] = 'sin'\n"
    "names[#names + 1] = 'cos'\n"
    "local function fn(k) if k == 'sin' or k == 'cos' then return math[k] end return game[k] end\n"
    "local b = {";

static const char tail[] =
    "}\n"
    "local function calls()\n"
    "  local i, n = 1, #b\n"
    "  while i + 1 <= n do\n"
    "    local f = fn(names[b[i] % #names + 1])\n"
    "    local argc = b[i + 1] % 7\n"
    "    local a = {}\n"
    "    for j = 1, argc do a[j] = V[(b[i + 1 + j] or 0) % #V + 1] end\n"
    "    pcall(f, a[1], a[2], a[3], a[4], a[5], a[6])\n"
    "    i = i + 2 + argc\n"
    "  end\n"
    "end\n"
    "calls()\n"
    "function on_frame() calls() end\n"
    "function on_join(p) calls() end\n"
    "function on_garib(p) calls() end\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    /* Each byte becomes up to four characters. */
    static char script[sizeof head + sizeof tail + 512 * 4];
    size_t n = 0, i;
    if (size > 512) {
        size = 512;
    }
    memcpy(script, head, sizeof head - 1);
    n = sizeof head - 1;
    for (i = 0; i < size; i++) {
        n += (size_t)snprintf(script + n, 5, "%u,", data[i]);
    }
    memcpy(script + n, tail, sizeof tail - 1);
    n += sizeof tail - 1;
    place[0] = place[1] = place[2] = 0;
    G64LuaLoad(script, (unsigned int)n);
    for (frames = 0; frames < 2; frames++) {
        G64LuaFrame();
        G64LuaEvent(1, frames % 2);
    }
    G64LuaReset();
    return 0;
}
