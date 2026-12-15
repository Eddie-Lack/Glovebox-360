-- Non-stop: the whole game in one run, with a timer.
--
-- The super-wayroom (docs/non-stop.md) is level 8. The game makes it and plays it: this script only keeps the time.
-- The time starts with Atlantis 1 and stops when the last crystal starts its flight to the fountain.
-- The session's value 0 holds the session's frame at Atlantis 1's start, plus 1; value 1 the frame at the stop,
-- plus 1. Both are 0 until they happen.
-- The host counts the cheats it takes in value 15: Level select, Checkpoint, Health and the cheats of the list. Value 2
-- holds that count at the start, plus 1. A run with a cheat after its start shows CHEATS after its time.
--
-- The packs Non-stop and Non-stop (Next World) have this same script.
local ATLANTIS1 = 10
local CHEATS = 15
local asked, baseAsked, stopAsked = false, false, false

-- A number of frames, 20 a second, as minutes, seconds and hundredths.
local function time_text(frames)
  local cs = frames * 5
  return string.format("%02d:%02d.%02d", cs // 6000, (cs // 100) % 60, cs % 100)
end

function on_frame()
  local start, stopped = game.session(0), game.session(1)
  if start == 0 and not asked and game.level() == ATLANTIS1 then
    -- The level's first frame on the session's clock.
    asked = game.add_session(0, game.clock() - game.frame() + 1)
  end
  if start == 0 and asked and not baseAsked then
    baseAsked = game.add_session(2, game.session(CHEATS) + 1)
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
  local base = game.session(2)
  if base > 0 and game.session(CHEATS) >= base then
    text = text .. "   CHEATS"
  end
  game.board(1, text)
end
