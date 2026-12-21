-- Non-stop: the whole game in one run, with a timer.
--
-- The super-wayroom (docs/non-stop.md) is level 8. The game makes it and plays it: this script keeps the time, shows
-- the level wins at the end of each world, and passes the pack's options for the ball to the game.
-- The time starts with Atlantis 1 and stops when the last crystal starts its flight to the fountain.
-- The session's value 0 holds the session's frame at Atlantis 1's start, plus 1; value 1 the frame at the stop,
-- plus 1. Both are 0 until they happen.
-- The host counts the cheats it takes in value 15: Checkpoint, Health and the cheats of the list. Level select
-- doesn't count. A session with a cheat shows CHEATS after the time, also for a cheat before the start: a held
-- cheat lasts. The host's custom options show CUSTOM there.
-- The host counts the level wins in values 2 to 5: a byte for each player, player p in value 2 + p // 4. A boss's
-- end sets value 7 to its world and value 8 to the session's frame then, plus 1. The game draws the medals at the
-- run's end from the same values.
-- With the option EACH PLAYER FINISHES, an exit moves only its own player, and each player has a finish of their
-- own: the frame their last crystal starts at the fountain. The host keeps player p's in value 32 + p, plus 1. The
-- time of a finish counts from the same start, Atlantis 1's. Value 1 isn't used then.
-- Non-stop has no lives. The host counts each player's deaths from the run's start in values 10 to 13: a byte for
-- each player, player p in value 10 + p // 4. The game shows them where it shows the lives, and the boards at the
-- run's end show them.
--
-- With the option CATCH-UP, a player with fewer level wins than the leader is faster, jumps higher and has more
-- power in the ball (catch_up). A run with CATCH-UP on at any time shows CATCH-UP after the time: the script asks
-- for value 14 once, and it stays.
--
-- The packs Non-stop and Non-stop (Next World) have this same script.
local ATLANTIS1 = 10
local CATCH_UP_USED = 14
local CHEATS = 15
local WINS, WORLD_END = 2, 8
local FINISH = 32
local DEATHS = 10
-- Frames the level wins show after a world's end.
local BOARD_TIME = 200
local asked, stopAsked, catchUpAsked = false, false, false
local boardShown = false

-- The option that has each player finish every level themselves.
local function alone()
  return game.option(5, "EACH PLAYER FINISHES", 0, 0, 1, 1, "OFF|ON") == 1
end

-- A number of frames, 20 a second, as minutes, seconds and hundredths.
local function time_text(frames)
  local cs = frames * 5
  return string.format("%02d:%02d.%02d", cs // 6000, (cs // 100) % 60, cs % 100)
end

-- The pack's options for the ball: the game's cheat ball, and the forms R may change the ball into. The game's
-- numbers of the forms: 1 rubber, 2 bowling, 8 bearing, 64 crystal.
local function ball()
  game.power_ball(game.option(0, "POWER BALL", 0, 0, 1, 1, "OFF|ON") == 1)
  local forms = 0
  if game.option(1, "RUBBER BALL", 1, 0, 1, 1, "OFF|ON") == 1 then forms = forms + 1 end
  if game.option(2, "BOWLING BALL", 1, 0, 1, 1, "OFF|ON") == 1 then forms = forms + 2 end
  if game.option(3, "BALL BEARING", 1, 0, 1, 1, "OFF|ON") == 1 then forms = forms + 8 end
  if game.option(4, "CRYSTAL BALL", 1, 0, 1, 1, "OFF|ON") == 1 then forms = forms + 64 end
  game.ball_forms(forms)
end

local function wins_of(p)
  return (game.session(WINS + p // 4) >> (8 * (p % 4))) & 0xFF
end

-- The option CATCH-UP: 0 off, 1 low, 2 medium, 3 high.
local function catch_up_strength()
  return game.option(6, "CATCH-UP", 0, 0, 3, 1, "OFF|LOW|MEDIUM|HIGH")
end

-- The wins a player trails the leader by that count, at most: more behind gives no more boost.
local CATCH_UP_CAP = 5

-- Each player here gets boosts that grow with the wins they trail the leader by, up to CATCH_UP_CAP, times the
-- strength: per win, 2 percent faster per step of strength, a jump 1 percent higher per step, and 2 percent more
-- power in the ball per step. At HIGH, 5 wins behind: 30, 15 and 30 percent. The leader is whoever has the most
-- wins, also in another level.
local function catch_up()
  local strength = catch_up_strength()
  if strength > 0 and game.session(CATCH_UP_USED) == 0 and not catchUpAsked then
    catchUpAsked = game.add_session(CATCH_UP_USED, 1)
  end
  local leader = 0
  for p = 0, 15 do
    leader = math.max(leader, wins_of(p))
  end
  for p = 0, 15 do
    if game.has_player(p) then
      local behind = math.min(leader - wins_of(p), CATCH_UP_CAP) * strength
      game.boost(p, 2 * behind, behind, 2 * behind)
    end
  end
end

local function deaths_of(p)
  return (game.session(DEATHS + p // 4) >> (8 * (p % 4))) & 0xFF
end

-- With EACH PLAYER FINISHES: player p's finish on the session's clock, plus 1, or nil. The host's value comes a few
-- frames after the finish; this level's own stop and its player fill the gap.
local function finish_of(p, stop, who)
  local v = game.session(FINISH + p)
  if v > 0 then
    return v
  end
  if stop and who == p then
    return stop + 1
  end
  return nil
end

local function clear_board()
  if boardShown then
    for line = 2, 8 do
      game.board(line, "")
    end
    boardShown = false
  end
end

-- With EACH PLAYER FINISHES, while a player in this level has finished: the finishes on lines 2 to 8, first first,
-- each with the player's deaths. Gives false when it shows nothing.
local function finishes(start, stop, who)
  local list, here = {}, false
  for p = 0, 15 do
    local f = finish_of(p, stop, who)
    if f then
      list[#list + 1] = p
      here = here or game.has_player(p)
    end
  end
  if not here or start == 0 then
    return false
  end
  table.sort(list, function(a, b)
    local fa, fb = finish_of(a, stop, who), finish_of(b, stop, who)
    if fa ~= fb then
      return fa < fb
    end
    return a < b
  end)
  game.board(2, "FINISHED")
  for k = 1, 6 do
    local p = list[k]
    game.board(k + 2, p and string.format("%d  {%d}  %s  %d DEATHS", k, p, time_text(finish_of(p, stop, who) - start),
      deaths_of(p)) or "")
  end
  boardShown = true
  return true
end

-- The level wins on lines 2 to 8 of the board for a while after a world's end, most first. Not with one player.
-- Gives false when it shows nothing.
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
    return false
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
  return true
end

-- After the run's stop, without EACH PLAYER FINISHES: each player's deaths on lines 2 to 8, fewest first. Gives
-- false when it shows nothing.
local function deaths_board()
  local list = {}
  for p = 0, 15 do
    if game.has_player(p) then
      list[#list + 1] = p
    end
  end
  if #list == 0 then
    return false
  end
  table.sort(list, function(a, b)
    if deaths_of(a) ~= deaths_of(b) then
      return deaths_of(a) < deaths_of(b)
    end
    return a < b
  end)
  game.board(2, "DEATHS")
  for k = 1, 6 do
    local p = list[k]
    game.board(k + 2, p and string.format("{%d}  %d", p, deaths_of(p)) or "")
  end
  boardShown = true
  return true
end

-- With EACH PLAYER FINISHES, the time on line 1: the clock, or once every player in this level has finished, the
-- latest of their finishes.
local function alone_now(stop, who)
  local latest, waiting = nil, false
  for p = 0, 15 do
    if game.has_player(p) then
      local f = finish_of(p, stop, who)
      if not f then
        waiting = true
      elseif not latest or f > latest then
        latest = f
      end
    end
  end
  if latest and not waiting then
    return latest
  end
  return game.clock() + 1
end

function on_frame()
  ball()
  catch_up()
  local start, stopped = game.session(0), game.session(1)
  local stop, who = game.clock_stop()
  local solo = alone()
  local ended = not solo and start > 0 and (stopped > 0 or stop ~= nil)
  if not board() and not (solo and finishes(start, stop, who)) and not (ended and deaths_board()) then
    clear_board()
  end
  if start == 0 and not asked and game.level() == ATLANTIS1 then
    -- The level's first frame on the session's clock.
    asked = game.add_session(0, game.clock() - game.frame() + 1)
  end
  if stop and stopped == 0 and not stopAsked and not solo then
    stopAsked = game.add_session(1, stop + 1)
  end
  if start == 0 then
    return
  end
  local now = game.clock() + 1
  if solo then
    now = alone_now(stop, who)
  elseif stopped > 0 then
    now = stopped
  elseif stop then
    now = stop + 1
  end
  local text = time_text(now - start)
  if game.session(CHEATS) ~= 0 then
    text = text .. "   CHEATS"
  end
  if game.custom() then
    text = text .. "   CUSTOM"
  end
  if game.session(CATCH_UP_USED) ~= 0 then
    text = text .. "   CATCH-UP"
  end
  game.board(1, text)
end
