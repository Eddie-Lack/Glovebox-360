-- Glod: pod racing. The race runs in the game (game.pod). This script reads the host's options, asks for the track's
-- scale, gives the race its racing line and starts it in the pack's start level.

local LEVEL = 9
-- The Training course at x 2.5, y 0.4, z 2.5 (docs/podrace/plan.md, section 8). At this height a pod climbs each step.
local SCALE = { 250, 40, 250 }

-- The racing line: x, y, z and half width for each point. `build/tests/podrace ROM line 9 250 40 250 lap` made it
-- from the level on the machine that ran it (docs/podrace/plan.md, "Making a track's line").
local LINE = {
    165, 32, 308, 300, 125, 0, 198, 300, 85, 0, 88, 300, 45, 0, -22, 300,
    5, 0, -132, 300, 5, 0, -228, 300, 5, 0, -324, 300, 5, 0, -420, 300,
    5, 0, -516, 300, 5, 0, -612, 300, 5, 13, -708, 300, 5, 13, -804, 300,
    5, 26, -900, 300, 5, 26, -996, 300, 5, 48, -1092, 300, 5, 48, -1188, 300,
    5, 48, -1284, 300, 5, 48, -1380, 300, 5, 28, -1476, 300, 5, 28, -1572, 300,
    5, 28, -1668, 300, 5, 20, -1764, 300, 5, 20, -1860, 300, 5, 48, -1956, 300,
    5, 48, -2052, 300, 5, 48, -2148, 300, 5, 26, -2244, 300, 5, 26, -2340, 300,
    5, 26, -2436, 300, 5, 20, -2532, 300, 5, 20, -2628, 300, 5, 20, -2724, 300,
    5, 48, -2820, 300, 5, 48, -2916, 300, 5, 48, -3012, 300, -35, 49, -3122, 300,
    -75, 30, -3232, 300, -115, 33, -3342, 300, -155, 36, -3452, 300, -85, 30, -3382, 300,
    -15, 25, -3312, 300, 55, 22, -3242, 300, 125, 52, -3172, 300, 145, 48, -3062, 300,
    165, 48, -2952, 300, 185, 48, -2842, 300, 205, 52, -2732, 300, 205, 52, -2636, 300,
    205, 52, -2540, 300, 205, 52, -2444, 300, 205, 20, -2348, 300, 205, 20, -2252, 300,
    255, 48, -2152, 288, 305, 48, -2052, 252, 355, 51, -1952, 180, 405, 20, -1852, 144,
    355, 20, -1752, 180, 305, 44, -1652, 216, 255, 40, -1552, 288, 205, 38, -1452, 300,
    205, 48, -1356, 300, 205, 48, -1260, 300, 205, 48, -1164, 300, 205, 26, -1068, 300,
    205, 26, -972, 300, 205, 26, -876, 300, 205, 13, -780, 300, 205, 13, -684, 300,
    205, 0, -588, 300, 205, 0, -492, 300, 205, 0, -396, 300, 205, 0, -300, 300,
    205, 0, -204, 300, 205, 0, -108, 300, 205, 0, -12, 300, 192, 0, 94, 300,
    178, 0, 201, 300,
}

local function scaled()
  local x, y, z = game.scale()
  return x == SCALE[1] and y == SCALE[2] and z == SCALE[3]
end

function on_frame()
  if game.level() ~= LEVEL then
    game.pod(false)
    return
  end
  -- The level starts again at the track's scale, and the script with it.
  if not scaled() then
    game.set_scale(SCALE[1], SCALE[2], SCALE[3])
    return
  end
  local laps = game.option(0, "LAPS", 3, 1, 9, 1)
  local bots = game.option(1, "BOTS", 7, 0, 15, 1)
  local difficulty = game.option(2, "DIFFICULTY", 2, 1, 4, 1)
  if game.pod_phase() == 0 then
    game.pod_line(LINE, true)
  end
  game.pod(true, laps, bots, difficulty)
end
