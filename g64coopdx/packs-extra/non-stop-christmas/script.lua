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
-- own: 60 frames after they come to the fountain. The host keeps player p's in value 32 + p, plus 1. The
-- time of a finish counts from the same start, Atlantis 1's. Value 1 isn't used then.
-- Non-stop has no lives. The host counts each player's deaths from the run's start in values 10 to 13: a byte for
-- each player, player p in value 10 + p // 4. The game shows them where it shows the lives, and the boards at the
-- run's end show them.
-- The boards wait until the medal ceremony is over: it takes their place on the screen.
-- After the ending the super-wayroom would play the ending again, because all its crystals are in. The players go on
-- to a level from there, with the final time on the screen: to Atlantis 1, and after a boss to the next world's first.
--
-- With the option CATCH-UP, a player with fewer level wins than the leader is faster, jumps higher and has more
-- power in the ball (catch_up). A run with CATCH-UP on at any time shows CATCH-UP after the time: the script asks
-- for value 14 once, and it stays.
--
-- The packs Non-stop and Non-stop (Next World) have this same script.
local ATLANTIS1 = 10
local CATCH_UP_USED = 14
local CHEATS = 15
local WINS, LAST_WORLD, WORLD_END = 2, 7, 8
local FINISH = 32
local DEATHS = 10
-- Frames the level wins show after a world's end.
local BOARD_TIME = 200
-- Frames from a finish to the end of its medal ceremony (the game's: 200 frames, from 10 on).
local CEREMONY = 212
local HALL, OUTRO = 8, 47
-- The outro's frame at which its last picture comes, with the game's large text over it.
local END_PICTURE = 690
local asked, stopAsked, catchUpAsked = false, false, false
local boardShown = false
local over     -- true in the super-wayroom after the run's end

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

-- The board on the left (game.board): line 1 the time, line 2 a title, lines 3 to 8 a row for each player. The chat
-- tells of each player's move to a level for some seconds, over the board's lower lines: with more than 4 players,
-- a board is SHORT rows long then.
local ROWS, SHORT, CHAT_TIME = 6, 3, 200

local function clear_board()
  if boardShown then
    for line = 2, ROWS + 2 do
      game.board(line, "")
    end
    game.hud_clear()
    boardShown = false
  end
end

-- Shows the title and a row for each player in the list, row(k, p) for its k-th, player p. When not all fit, the last
-- row is each screen's own: a player who comes later in the list has their own row there.
local function show_board(title, list, row)
  local room = #list > 4 and game.frame() < CHAT_TIME and SHORT or ROWS
  local common = #list > room and room - 1 or #list
  game.board(2, title)
  for k = 1, ROWS do
    game.board(k + 2, k <= common and row(k, list[k]) or "")
  end
  game.hud_clear()
  if common < #list then
    local mine = {}
    for k = room, #list do
      mine[list[k]] = row(k, list[k])
    end
    for p = 0, 15 do
      game.hud_text(p, 14, 53 + 11 * (room + 2), mine[p] or mine[list[room]], 0xFFFFC8, 1, true)
    end
  end
  boardShown = true
end

-- True while the medal ceremony of the run's end shows, or is about to. With EACH PLAYER FINISHES the outro has one,
-- after the first finish of a player there. In other levels each finish has one, and close ones share it.
local function ceremony(stopped, stop, who, solo)
  local now = game.clock() + 1
  if not solo then
    local last = stopped > 0 and stopped or stop and stop + 1 or 0
    return last > 0 and now - last < CEREMONY
  end
  local first, latest
  for p = 0, 15 do
    local f = game.has_player(p) and finish_of(p, stop, who)
    if f then
      first, latest = math.min(first or f, f), math.max(latest or f, f)
    end
  end
  local from = game.level() == OUTRO and first or latest
  return from ~= nil and now - from < CEREMONY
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
  show_board("FINISHED", list, function(k, p)
    return string.format("%d  {%d}  %s  %d DEATHS", k, p, time_text(finish_of(p, stop, who) - start), deaths_of(p))
  end)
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
  show_board("LEVEL WINS", list, function(k, p)
    return string.format("%d  {%d}  %d", k, p, wins_of(p))
  end)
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
  show_board("DEATHS", list, function(_, p)
    return string.format("{%d}  %d", p, deaths_of(p))
  end)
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

-- The computer's players (the Debug menu's Bots). In the super-wayroom they walk to the nearest door of a world's first
-- level, or from the last gate to the fountain, and in Atlantis 1 its way from the start to the exit. They jump where
-- they come no nearer. In the other levels they wander by themselves.
local ROUTE = {
  {-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}, {-40, 130, -1547}, {190, 153, -1775},
  {60, 153, -2016}, {-60, 153, -2256}, {80, 205, -2534}, {80, 211, -2691},
}
local bot = {}      -- by player: the place it walks to, how near it came, and the frames since

-- The way to walk in this level, or nil. The picture over the way into world w's first
-- level has the tag 111 + 30 w.
local function way(x, y)
  if game.level() == ATLANTIS1 then
    return ROUTE
  elseif game.level() ~= HALL then
    return nil
  elseif math.abs(x) < 700 then
    return {{0, y, 600}, {0, y, 250}}
  end
  local door
  for k = 0, game.platform_count() - 1 do
    local dx, dy, dz, tag = game.platform(k)
    if dx and tag > 130 and (tag - 111) % 30 == 0 and (not door or math.abs(dx - x) < math.abs(door[1] - x)) then
      door = {dx - 120, y, dz - 60}
    end
  end
  return door and {door}
end

local function run_bot(p)
  local x, y, z = game.pos(p)
  local b = bot[p]
  if not x or game.dying(p) then
    bot[p] = nil
    game.press(p)
    return
  end
  if not b then
    -- At the start, or back from a death: the first place that is still ahead.
    b = {route = way(x, y), at = 1, near = 1e9, stuck = 0}
    bot[p] = b
    while b.route and b.at < #b.route and b.route[b.at][3] > z + 60 do
      b.at = b.at + 1
    end
  end
  local r = b.route and b.route[b.at]
  if not r then
    return
  end
  local d = ((r[1] - x) ^ 2 + (r[3] - z) ^ 2) ^ 0.5
  if d < b.near - 8 then
    b.near, b.stuck = d, 0
  else
    b.stuck = b.stuck + 1
  end
  if d < 45 and b.at < #b.route and math.abs(r[2] - y) < 70 then
    b.at, b.near, b.stuck = b.at + 1, 1e9, 0
  end
  -- A jump, and a second one in the air.
  local c = game.frame() % 40
  local jump = b.stuck > 8 or r[2] > y + 25 and d < 200
  game.walk(p, r[1], r[3], jump and (c < 8 or c >= 12 and c < 18) and 0x8000 or 0)
end

local function run_bots()
  for p = 0, 15 do
    if game.has_player(p) and game.bot(p) then
      run_bot(p)
    end
  end
end

-- At the gate that the last boss leads to, the game's camera stands in the cave's dark tunnel and looks out: its
-- picture is black. A player who arrives there, or comes back there after a death, has a camera behind the glove, which
-- looks in at the fountain, until they leave the gate. A player has no place yet in the first frame.
-- The frames in which a new player, or one who died, turns up at the gate.
local GATE_WAIT = 60
local since, view = {}, {}  -- by player: the frame of their arrival or of their last death, true with the camera

local function gate_view()
  if game.level() ~= HALL then
    return
  end
  local now = game.frame()
  for p = 0, 15 do
    if not game.has_player(p) then
      since[p], view[p] = nil, nil
    else
      local x, y, z = game.pos(p)
      if not since[p] or game.dying(p) then
        since[p] = now
      end
      local new = now - since[p] < GATE_WAIT
      if x and math.abs(x) < 150 and z > 930 and z < 1200 and (view[p] or new) then
        view[p] = true
        game.camera(p, x, y + 75, z + 160, x, y + 30, z)
      elseif view[p] and not new then
        view[p] = nil
        game.camera(p)
      end
    end
  end
end

function on_start()
  game.tips(false)
end

function on_frame()
  gate_view()
  run_bots()
  ball()
  catch_up()
  local start, stopped = game.session(0), game.session(1)
  local stop, who = game.clock_stop()
  local solo = alone()
  local level = game.level()
  local ended = not solo and start > 0 and (stopped > 0 or stop ~= nil) and (level == HALL or level == OUTRO)
  -- The run ended before this level began: the ending has played.
  if over == nil then
    over = not solo and stopped > 0 and level == HALL
  end
  if over and game.frame() % 20 == 1 then
    local w = game.session(LAST_WORLD)
    game.to_level(w < 6 and ATLANTIS1 + 5 * w or ATLANTIS1)
  end
  if ceremony(stopped, stop, who, solo) or level == OUTRO and game.frame() >= END_PICTURE or
    not (stopped == 0 and board()) and not (solo and finishes(start, stop, who)) and not (ended and deaths_board()) then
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

-- Christmas. The lines above are Non-stop's script, unchanged (make test compares them).
-- Snow falls on every screen: FLAKES white stars and dots, each with its own speed, a new column for each fall and a
-- sway from side to side. Their places come from the session's clock alone, the same on every machine.
-- Every level has a pale haze, and its garibs are red and green in turn.
-- With the option ICE, every ground is as slippery as the game's ice.
local FLAKES = 36
local HAZE_NEAR, HAZE_FAR, HAZE = 965, 1000, 0xDDE8F5
local RED, GREEN = 0xFF3838, 0x38D048

local function snow()
  local t = game.clock()
  for k = 0, FLAKES - 1 do
    local fall = k * 67 + t * (2 + k % 3)
    local sway = (t + k * 7) % 40
    if sway > 20 then
      sway = 40 - sway
    end
    local x = (k * 89 + fall // 240 * 53 + sway // 2) % 320
    game.hud_text(-1, x, fall % 240, k % 2 == 0 and "*" or ".", 0xFFFFFF, 1)
  end
end

local function garibs()
  for k = 0, game.garib_count() - 1 do
    game.tint_garib(k, k % 2 == 0 and RED or GREEN)
  end
end

local non_stop_start, non_stop_frame = on_start, on_frame

function on_start()
  non_stop_start()
  game.set_fog(HAZE_NEAR, HAZE_FAR, HAZE)
  garibs()
end

function on_frame()
  -- Non-stop's boards clear the screen's items and draw their own. The snow comes after them.
  game.hud_clear()
  non_stop_frame()
  game.slippery(game.option(7, "ICE", 0, 0, 1, 1, "OFF|ON") == 1)
  if game.frame() % 20 == 0 then
    garibs()
  end
  snow()
end
