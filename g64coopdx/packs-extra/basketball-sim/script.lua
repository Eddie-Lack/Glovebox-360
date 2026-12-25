-- Basketball Sim: the basketball match in its sim style (game.hoops with style 1). Gloves with longer arms and legs
-- play four quarters with a shot clock, inbound passes, out of bounds, fouls and free throws, and no power-ups. The
-- game runs the match. This script reads the host's options, writes the board and the legend, and shows each event
-- for a short time. The winner stays on the board until the next game, and a break's label until the next period.
-- The legend shows for 7 seconds after a player joins, at a tip-off, in a break between periods, and while the
-- player holds L.

local LEVEL = 38
local EVENT_FRAMES = 2 * 20       -- how long an event stays on the board, in frames
local LEGEND_FRAMES = 7 * 20      -- how long the legend shows

local TEAM = { [0] = "RED", [1] = "BLUE" }

local here = {}
local lastKey                     -- the latest event seen, as its kind and frame
local eventText = ""
local eventUntil = 0
local legendOn = {}
local legendUntil = {}            -- the frame each player's legend goes away
local winText = ""
local places = 0                  -- the places of both teams together
local breakText = ""              -- the break's label: it stays on the board until the next period
local inbound = {}                -- true for the player who passes the ball in: they hold it and can't walk or shoot
local held = {}                   -- how long each player has held the ball with the shot clock not started, in frames
local SHOT_CLOCK = 20 * 20        -- a full shot clock

local function clock(frames)
  local s = (frames + 19) // 20
  return (s // 60) .. ":" .. string.format("%02d", s % 60)
end

-- The period: Q1 to Q4, then OT, OT2 and up.
local function period(q)
  if q <= 4 then return "Q" .. q end
  if q == 5 then return "OT" end
  return "OT" .. (q - 4)
end

-- Who did it: the player's name, or the team's name for a bot.
local function who(p, team)
  if p >= 0 then return "{" .. p .. "}" end
  return TEAM[team] or ""
end

local function event_text(kind, p, team, value)
  if kind == 1 then return who(p, team) .. " SCORES 2" end
  if kind == 2 then return who(p, team) .. " THREE" end
  if kind == 3 then return who(p, team) .. " DUNK" end
  if kind == 4 then return who(p, team) .. " BLOCK" end
  if kind == 5 then return who(p, team) .. " STEAL" end
  if kind == 8 then return "SHOT CLOCK" end
  if kind == 9 then return (TEAM[value] or "") .. " WINS" end
  if kind == 10 then return "OVERTIME" end
  if kind == 11 then return "TIP-OFF" end
  if kind == 12 then
    if value == 1 then return "AND ONE" end
    return who(p, team) .. " FOUL"
  end
  if kind == 13 then
    if value == 1 then return "" end
    return who(p, team) .. " MISSES"
  end
  if kind == 14 then return "OUT OF BOUNDS" end
  if kind == 15 then
    if value == 2 then return "HALFTIME" end
    return "END OF " .. period(value)
  end
  return ""
end

-- The game draws a line a little wider than it measures it. The space at each line's end keeps the text in the box.
local function legend()
  game.legend(1, "[A]  PASS / STEAL ")
  game.legend(2, "[B]  SHOOT / JUMP ")
  game.legend(3, "[Z]  SPRINT ")
  game.legend(4, "[R]  PROTECT / HANDS UP ")
  game.legend(5, "[CD] [CU]  SWITCH ")
  game.legend(6, "[CR]  FOUL ")
end

-- The shot clock starts when an inbound pass lands. The passer sees the label for as long as they hold the ball. Who
-- catches the pass has the ball for one frame before the clock starts.
local function inbounds()
  local phase = game.hoops_phase()
  local wait = (phase == 2 or phase == 5) and game.hoops_shot_clock() == SHOT_CLOCK
  for q = 0, 15 do
    held[q] = here[q] and wait and game.hoops_has_ball(q) and (held[q] or 0) + 1 or 0
    local now = held[q] > 1
    if now ~= (inbound[q] or false) then
      inbound[q] = now
      game.hud_clear(q)
      if now then game.hud_text(q, 160, 200, "INBOUND", 0xFFFFFF, 2) end
    end
  end
end

function on_join(p)
  here[p] = true
  legendUntil[p] = game.frame() + LEGEND_FRAMES
end

function on_leave(p)
  here[p] = nil
  inbound[p] = nil
  game.hud_clear(p)
  legendOn[p] = nil
  legendUntil[p] = nil
end

function on_frame()
  if game.level() ~= LEVEL then
    game.hoops(false)
    return
  end
  local minutes = game.option(0, "QUARTER LENGTH", 1, 1, 5, 1, "MIN")
  local size = game.option(1, "TEAM SIZE", 3, 1, 5, 1)
  places = 2 * size
  local bots = game.option(2, "BOTS", 2, 1, 3, 1, "EASY|MEDIUM|HARD")
  local fouls = game.option(3, "FOULS", 1, 0, 1, 1, "OFF|ON")
  game.hoops(true, size, minutes, bots, false, 1, fouls == 1)

  local f = game.frame()
  local kind, p, team, value, at = game.hoops_event()
  local key = kind .. ":" .. at
  if kind ~= 0 and key ~= lastKey then
    lastKey = key
    local text = event_text(kind, p, team, value)
    if text ~= "" then
      eventText = text
      eventUntil = f + EVENT_FRAMES
    end
    if kind == 9 then winText = eventText end
    if kind == 10 or kind == 15 then breakText = text end
  end

  if f % 5 == 0 or f == eventUntil then
    local line = "RED " .. game.hoops_score(0) .. "   BLUE " .. game.hoops_score(1)
    local q = game.hoops_period()
    if q > 0 then line = line .. "   " .. period(q) .. " " .. clock(game.hoops_clock()) end
    local phase = game.hoops_phase()
    local shot = game.hoops_shot_clock()
    if phase == 2 or phase == 5 then
      line = line .. "   SHOT " .. (shot + 19) // 20
    end
    game.board(1, line)
    if phase == 4 then
      game.board(2, winText)
    elseif phase == 7 then
      game.board(2, breakText)
    else
      game.board(2, f < eventUntil and eventText or "")
    end
  end

  inbounds()
  legend()
  for q = 0, 15 do
    -- The legend shows after a join, at a tip-off, in a break, and while the player holds L.
    local ph = game.hoops_phase()
    local again = ph == 1 or ph == 7 or ((game.buttons(q) or 0) & 0x0020) ~= 0
    local want = here[q] and (f < (legendUntil[q] or 0) or again) or false
    if want ~= (legendOn[q] or false) then
      legendOn[q] = want
      game.legend_show(q, want)
    end
  end
end

-- The players that the computer plays (the Debug menu's Bots). With the ball a bot drives to the hoop, passes, shoots
-- a three or drives again, in turn. Without it, it switches to the teammate nearest the ball, guards and steals.
local RIM_X, MID_Z = 282, 1300
local THREE = 190                 -- a bot's three starts this near the rim, outside the arc
local DUNK = 34                   -- a dunk starts this near the rim
local STEAL = 50                  -- a steal every so many frames: a missed one can be a foul
local botHold = {}                -- how long each bot has held the ball, in frames
local botTurn = {}                -- how often each bot has had it
local botPass = {[0] = 0, 0}   -- the frame until which a team stands still for a pass on its way
local botShot = {}                -- the frames a bot's B stays down
local ballX, ballZ = 0, MID_Z     -- where a player last had the ball, or the hoop they shot at

-- The player who holds the ball. nil for one of the match's own bots, or for nobody.
local function ball_holder()
  for q = 0, 15 do
    if here[q] and game.hoops_has_ball(q) then return q end
  end
end

local function bot_attack(p, x, z, rim)
  local held = (botHold[p] or 0) + 1
  botHold[p] = held
  if held == 1 then botTurn[p] = (botTurn[p] or p) + 1 end
  local move = botTurn[p] % 4
  local d = math.sqrt((x - rim) ^ 2 + (z - MID_Z) ^ 2)
  local down = botShot[p] or 0
  if down > 0 then
    -- B stays down for 8 frames and then goes up: the best release.
    botShot[p] = down - 1
    game.press(p, down > 1 and 0x4000 or 0, 0, 0)
  elseif inbound[p] then
    game.press(p, held % 12 == 10 and 0x8000 or 0, 0, 0)
    if held % 12 == 10 then botPass[game.hoops_team(p)] = game.frame() + 30 end
  elseif game.hoops_phase() == 6 then
    if held == 20 then botShot[p] = 9 end
    game.press(p, held == 20 and 0x4000 or 0, 0, 0)
  elseif move == 1 and held > 25 or held > 120 then
    game.press(p, held % 4 < 2 and 0x8000 or 0, 0, 0)
    botPass[game.hoops_team(p)] = game.frame() + 30
  elseif d < (move == 2 and THREE or DUNK) and held > 8 then
    botShot[p] = 9
    game.walk(p, rim, MID_Z, 0x4000)
  else
    game.walk(p, rim, MID_Z + (held // 30 % 2 == 0 and 40 or -40) * (d > 100 and 1 or 0), 0x2000)
  end
end

-- Where a team's players wait while a teammate has the ball: as a part of the way to the rim, and across the court.
local SPOTS = { { 0.55, -110 }, { 0.55, 110 }, { 0.85, -140 }, { 0.85, 140 }, { 0.15, 0 } }

local function bots()
  local holder = ball_holder()
  local f = game.frame()
  local phase = game.hoops_phase()
  local place = {[0] = 0, 0}
  if holder then
    local x, _, z = game.pos(holder)
    ballX, ballZ = x, z
    if (botShot[holder] or 0) > 0 then
      ballX, ballZ = game.hoops_team(holder) == 0 and RIM_X - 30 or 30 - RIM_X, MID_Z
    end
  end
  -- Each team's players in their order, and the one of each team who is nearest to the holder.
  local players = 0
  local list, near, best = { [0] = {}, {} }, {}, {}
  for p = 0, 15 do
    local team = here[p] and game.hoops_team(p) or -1
    local x, _, z = game.pos(p)
    if x and team >= 0 then
      players = players + 1
      table.insert(list[team], p)
      local d = (x - ballX) ^ 2 + (z - ballZ) ^ 2
      if not best[team] or d < best[team] then near[team], best[team] = p, d end
    end
  end
  for p = 0, 15 do
    local team = here[p] and game.hoops_team(p) or -1
    local x, _, z = game.pos(p)
    if x and team >= 0 then
      local n = place[team]
      place[team] = n + 1
      if game.bot(p) then
        local rim = team == 0 and RIM_X or -RIM_X
        if holder == p then
          bot_attack(p, x, z, rim)
        else
          botHold[p], botShot[p] = 0, 0
          local side = (n % 2 == 0 and 1 or -1) * (40 + 30 * (n // 2))
          local press = (f + p * 5) % 20 == 0 and 0x0004 or 0
          if holder and game.hoops_team(holder) == team then
            local spot = SPOTS[n % #SPOTS + 1]
            game.walk(p, rim * spot[1], MID_Z + spot[2], 0)
          elseif holder then
            -- The nearest of the team goes to the ball. The others stand between their opponent and their own hoop.
            local a, _, c = game.pos(holder)
            local man = list[1 - team][n + 1]
            local mx, _, mz = 0, 0, MID_Z
            if man then mx, _, mz = game.pos(man) end
            if near[team] == p then
              game.walk(p, a - (rim > 0 and 12 or -12), c, press | ((f + p) % STEAL == 0 and 0x8000 or 0))
            elseif man and man ~= holder then
              game.walk(p, mx + (-rim - mx) * 0.2, mz + (MID_Z - mz) * 0.2, press)
            else
              game.walk(p, -rim * 0.7, MID_Z + side, press)
            end
          elseif f < botPass[team] then
            game.press(p, 0, 0, 0)
          elseif players >= places and n < 2 and phase == 2 then
            -- Nobody has the ball: two of the team look for it round the place where it was.
            local turn = (f // 15 + 2 * n) % 4
            game.walk(p, ballX + (turn < 2 and 40 or -40), ballZ + (turn % 3 == 0 and 40 or -40), 0)
          else
            game.walk(p, phase == 2 and -rim * 0.5 or 0, MID_Z + side,
              press | ((f + p) % STEAL == 0 and 0x8000 or 0))
          end
        end
      end
    end
  end
end

do
  local match = on_frame
  function on_frame()
    match()
    if game.level() == LEVEL then bots() end
  end
end
