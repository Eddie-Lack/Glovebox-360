-- Glod: pod racing. The race runs in the game (game.pod). This script reads the host's options, asks for the track's
-- scale, and starts the race in the pack's start level.

local LEVEL = 9
local SCALE = { 250, 150, 250 } -- the Training course at x 2.5, y 1.5, z 2.5 (docs/podrace/plan.md, section 8)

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
  game.pod(true, laps)
end
