-- The test's script for C-up in the first-person view (tests/rom/rules.c).
testWalked = 0
local fromX, fromZ = 0, 0
game.first_person("steady")

function on_frame()
  local f = game.frame()
  -- Player 0 presses C-up at frame 130 and holds the stick from frame 145 to frame 170.
  if f == 142 then
    local x, _, z = game.pos(0)
    fromX, fromZ = x, z
  end
  if f == 176 then
    local x, _, z = game.pos(0)
    testWalked = math.sqrt((x - fromX) ^ 2 + (z - fromZ) ^ 2)
  end
end
