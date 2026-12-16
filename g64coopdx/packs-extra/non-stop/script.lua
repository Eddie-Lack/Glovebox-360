-- Non-stop: the whole game in one run, with a timer.
--
-- The super-wayroom (docs/non-stop.md) is level 8. The game makes it and plays it: this script keeps the time, shows
-- the level wins at the end of each world, and passes the pack's options for the ball to the game.
-- The time starts with Atlantis 1 and stops when the last crystal starts its flight to the fountain.
-- The session's value 0 holds the session's frame at Atlantis 1's start, plus 1; value 1 the frame at the stop,
-- plus 1. Both are 0 until they happen.
-- The host counts the cheats it takes in value 15: Checkpoint, Health and the cheats of the list. Level select
-- doesn't count. A session with a cheat shows CHEATS after the time, also for a cheat before the start: a held
-- cheat lasts.
-- The host counts the level wins in values 2 to 5: a byte for each player, player p in value 2 + p // 4. A boss's
-- end sets value 7 to its world and value 8 to the session's frame then, plus 1. The game draws the medals at the
-- run's end from the same values.
--
-- The packs Non-stop and Non-stop (Next World) have this same script.
local ATLANTIS1 = 10
local CHEATS = 15
local WINS, WORLD_END = 2, 8
-- Frames the level wins show after a world's end.
local BOARD_TIME = 200
local asked, stopAsked = false, false
local boardShown = false

-- A number of frames, 20 a second, as minutes, seconds and hundredths.
local function time_text(frames)
  local cs = frames * 5
  return string.format("%02d:%02d.%02d", cs // 6000, (cs // 100) % 60, cs % 100)
end

-- The pack's options for the ball: the game's cheat ball, and the forms R may change the ball into. The game's
-- numbers of the forms: 1 rubber, 2 bowling, 8 bearing, 64 crystal.
local function ball()
  game.power_ball(game.option(0, "POWER BALL", 0, 0, 1) == 1)
  local forms = 0
  if game.option(1, "RUBBER BALL", 1, 0, 1) == 1 then forms = forms + 1 end
  if game.option(2, "BOWLING BALL", 1, 0, 1) == 1 then forms = forms + 2 end
  if game.option(3, "BALL BEARING", 1, 0, 1) == 1 then forms = forms + 8 end
  if game.option(4, "CRYSTAL BALL", 1, 0, 1) == 1 then forms = forms + 64 end
  game.ball_forms(forms)
end

local function wins_of(p)
  return (game.session(WINS + p // 4) >> (8 * (p % 4))) & 0xFF
end

-- The level wins on lines 2 to 8 of the board for a while after a world's end, most first. Not with one player.
local function board()
  local at = game.session(WORLD_END)
  local list = {}
  if at > 0 and game.clock() + 1 - at < BOARD_TIME then
    for p = 0, 15 do
      if wins_of(p) > 0 or game.has_player(p) then
        list[#list + 1] = p
      end
    end
  end
  if #list < 2 then
    if boardShown then
      for line = 2, 8 do
        game.board(line, "")
      end
      boardShown = false
    end
    return
  end
  table.sort(list, function(a, b)
    if wins_of(a) ~= wins_of(b) then
      return wins_of(a) > wins_of(b)
    end
    return a < b
  end)
  game.board(2, "LEVEL WINS")
  for k = 1, 6 do
    local p = list[k]
    game.board(k + 2, p and string.format("%d  {%d}  %d", k, p, wins_of(p)) or "")
  end
  boardShown = true
end

function on_frame()
  ball()
  board()
  local start, stopped = game.session(0), game.session(1)
  if start == 0 and not asked and game.level() == ATLANTIS1 then
    -- The level's first frame on the session's clock.
    asked = game.add_session(0, game.clock() - game.frame() + 1)
  end
  local stop = game.clock_stop()
  if stop and stopped == 0 and not stopAsked then
    stopAsked = game.add_session(1, stop + 1)
  end
  if start == 0 then
    return
  end
  local now = game.clock() + 1
  if stopped > 0 then
    now = stopped
  elseif stop then
    now = stop + 1
  end
  local text = time_text(now - start)
  if game.session(CHEATS) ~= 0 then
    text = text .. "   CHEATS"
  end
  game.board(1, text)
end
