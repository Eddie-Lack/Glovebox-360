-- The test's script for the calls on a free ball, its size, the camera, the stick and a glove's turn (tests/rom/rules.c).
testPlaced, testPushed, testTurned, testMoved, testSpeed = 0, 0, 0, 0, 0
testStickX, testStickY, testCamX, testWalked = 0, 0, 0, 0
local fromX, lookX, lookZ = 0, 0, 0
testSize, testOther, testBack = 0, 0, 0

function on_frame()
  local f = game.frame()
  if not game.has_player(0) or not game.has_player(1) then return end
  if f == 100 then
    -- Player 0's ball goes above the glove and gets a speed.
    local x, y, z = game.pos(0)
    fromX = x
    testPlaced = game.ball_place(0, x, y + 50, z) and 1 or 0
    testPushed = game.ball_push(0, 2, 3, 0) and 1 or 0
    testCamX = x + 7
    game.ball_size(0, 6)
  end
  if f == 150 then
    testSize, testOther = game.ball_size(0), game.ball_size(1)
    game.ball_size(0, 0)
  end
  if f == 230 then testBack = game.ball_size(0) end
  if f == 101 then
    local vx, vy, vz = game.ball_speed(0)
    testSpeed = vx
  end
  if f == 104 then
    local x, y, z = game.ball_pos(0)
    testMoved = x - fromX
  end
  -- Player 0's camera is the script's from frame 100 to frame 199.
  if f >= 100 and f < 200 then game.camera(0, testCamX, 150, -40, testCamX, 0, 60) end
  if f == 200 then game.camera(0) end
  -- Player 0 presses C-up at frame 130 and holds the stick from frame 145 to frame 170.
  if f == 142 then
    local x, _, z = game.pos(0)
    lookX, lookZ = x, z
  end
  if f == 176 then
    local x, _, z = game.pos(0)
    testWalked = math.sqrt((x - lookX) ^ 2 + (z - lookZ) ^ 2)
  end
  if f == 150 then testTurned = game.turn(1, 1) and 1 or 0 end
  local sx, sy = game.stick(1)
  if sx and sy > testStickY then testStickX, testStickY = sx, sy end
end
