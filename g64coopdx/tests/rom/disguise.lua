-- The test's script for gloves that look like an object (tests/rom/hide.c). The test sets testPlayers and testAt.
-- Every player turns into object 0 in the script's frame testAt with all the players. From 300 frames after that, for
-- 120 frames, the script adds up how far each glove walks. testStage is 1 at the first of those frames and 2 at the
-- last.
testStage, testOk, testWalk0, testWalk1 = 0, -1, 0, 0
local n = 0
local last = {}

function on_frame()
  for p = 0, testPlayers - 1 do
    if not game.has_player(p) then return end
  end
  n = n + 1
  if n == testAt then
    testOk = 1
    for p = 0, testPlayers - 1 do
      if not game.disguise(p, 0) then testOk = 0 end
    end
  end
  if n < testAt + 300 or n > testAt + 420 then return end
  for p = 0, testPlayers - 1 do
    local x, y, z = game.pos(p)
    if last[p] then
      local d = math.sqrt((x - last[p][1]) ^ 2 + (z - last[p][2]) ^ 2)
      if p == 0 then testWalk0 = testWalk0 + d else testWalk1 = testWalk1 + d end
    end
    last[p] = {x, z}
  end
  testStage = n == testAt + 420 and 2 or 1
end
