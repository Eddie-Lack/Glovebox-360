-- Tag: one player is "it". Touching another player passes it on. The player who is it longest in a round loses.
--
-- A round starts with READY_FRAMES in which the player who is it stands still and no touch counts. Then it lasts the
-- round time (round_frames()). The board shows each player's time as it, and IT marks who is it now. The player who
-- is it carries their ball, which pulses red, with IT over it. The player who passed it can't get it back for
-- IMMUNE_FRAMES. The first player to be it comes from the session's seed. Each new round starts with the next player
-- by number. A player who comes in during a round starts with no time. If the player who is it leaves, the next
-- player by number is it. The board counts the rounds each player lost.
-- The level's exits are shut during a round: an exit takes everyone along and would end it. The game needs at least
-- 2 players.

-- The pause menu has no Checkpoint: it would take a player away from the others at once.
game.pause_row("checkpoint", false)
-- Mr Tip's box would cover the screen.
game.tips(false)

-- Frames in a round: the option ROUND TIME, 3 minutes unless the host sets it. A shorter round time can end a round
-- that runs at once.
local function round_frames()
  return game.option(0, "ROUND TIME", 3, 1, 10, 1, "MIN") * 1200
end

-- Times in frames, 20 a second.
local READY_FRAMES = 4 * 20
local IMMUNE_FRAMES = 2 * 20
local END_FRAMES = 8 * 20
local TOUCH = 35                  -- how near "it" must come to another player
local BALL_UP = 45                -- how high over the glove its ball is put: the glove catches it

local phase = "wait"              -- "wait", "ready", "play" or "end"
local phaseFrom = 0
local here = {}
local itTime = {}                 -- frames as it in this round, by player
local lost = {}                   -- the rounds each player lost
local it                          -- the player who is it
local passedBy                    -- the player who passed it last, and is safe until safeUntil
local safeUntil = 0
local firstIt                     -- the player who was it first in the round
local loser
local round = 0
local waitShown = -1000
local marked                      -- the player whose ball shows that they are it
local IT_COLOR = 0xFF2020

local function count_here()
  local n = 0
  for p = 0, 15 do
    if here[p] then n = n + 1 end
  end
  return n
end

-- The ball of the player who is it pulses red and comes to their glove; nobody's when p is nil. A ball that the
-- glove holds stays in it.
local function mark(p)
  if marked ~= p then
    if marked and here[marked] then game.tint_ball(marked) end
    marked = p
    if p then game.tint_ball(p, IT_COLOR) end
  end
  if p then
    local x, y, z = game.pos(p)
    if x and not game.dying(p) then game.ball_place(p, x, y + BALL_UP, z) end
    game.ball_text(p, "IT", 2)
  end
end

local function burst(p, kind)
  local x, y, z = game.pos(p)
  if x then game.effect(kind, x, y + 10, z) end
end

local function clock(frames)
  local s = frames // 20
  return (s // 60) .. ":" .. string.format("%02d", s % 60)
end

local function seconds(frames)
  return (frames + 19) // 20
end

local function near(a, b)
  if game.dying(a) or game.dying(b) then return false end
  local ax, ay, az = game.pos(a)
  local bx, by, bz = game.pos(b)
  if not ax or not bx then return false end
  local dx, dy, dz = ax - bx, ay - by, az - bz
  return dx * dx + dy * dy + dz * dz < TOUCH * TOUCH
end

-- The next player by number after p, or the session's seed's pick when p is nil.
local function next_player(p)
  local list = {}
  for q = 0, 15 do
    if here[q] then list[#list + 1] = q end
  end
  if #list == 0 then return nil end
  if not p then return list[game.seed() % #list + 1] end
  for i = 1, #list do
    if list[i] > p then return list[i] end
  end
  return list[1]
end

-- The board: the players by their time as it, longest first. 7 fit.
local function board()
  local list = {}
  for p = 0, 15 do
    if here[p] then list[#list + 1] = p end
  end
  table.sort(list, function(a, b)
    if (itTime[a] or 0) ~= (itTime[b] or 0) then return (itTime[a] or 0) > (itTime[b] or 0) end
    return a < b
  end)
  local left = phase == "ready" and round_frames() or
    phase == "play" and math.max(round_frames() - (game.frame() - phaseFrom), 0) or 0
  game.board(1, "TAG  ROUND " .. round .. "  " .. clock(left))
  for i = 1, 7 do
    local p = list[i]
    if p then
      local mark = p == it and phase ~= "end" and "IT " or p == loser and phase == "end" and "X  " or "   "
      local losses = lost[p] and "  " .. lost[p] .. " LOST" or ""
      game.board(i + 1, mark .. "{" .. p .. "} " .. clock(itTime[p] or 0) .. losses)
    else
      game.board(i + 1, "")
    end
  end
end

local function clear_board()
  for i = 1, 8 do game.board(i, "") end
end

local function start_round()
  game.hud_clear()
  if it and here[it] then game.freeze(it, false) end
  if count_here() < 2 then
    phase = "wait"
    mark(nil)
    it = nil
    clear_board()
    game.lock_exit(false)
    return
  end
  game.lock_exit(true)
  round = round + 1
  itTime = {}
  firstIt = next_player(firstIt)
  it = firstIt
  passedBy = nil
  loser = nil
  game.freeze(it, true)
  phase = "ready"
  phaseFrom = game.frame()
  board()
end

local function end_round()
  phase = "end"
  phaseFrom = game.frame()
  loser = nil
  for p = 0, 15 do
    if here[p] and (loser == nil or (itTime[p] or 0) > (itTime[loser] or 0)) then loser = p end
  end
  lost[loser] = (lost[loser] or 0) + 1
  for p = 0, 15 do
    if here[p] then game.sound(p, p == loser and "bad" or "good") end
  end
  burst(loser, "explosion")
  game.hud_text(-1, 160, 72, "{" .. loser .. "} LOSES")
  game.lock_exit(false)
  board()
end

function on_join(p)
  here[p] = true
  itTime[p] = itTime[p] or 0
end

function on_leave(p)
  here[p] = nil
  itTime[p] = nil
  lost[p] = nil
  if p == passedBy then passedBy = nil end
  if p == marked then
    -- The next player in this place has a ball of its own color.
    game.tint_ball(p)
    marked = nil
  end
  if p == it and (phase == "play" or phase == "ready") then
    game.freeze(p, false)
    it = next_player(p)
    if it and phase == "ready" then game.freeze(it, true) end
  end
end

function on_frame()
  local f = game.frame()
  if phase == "wait" then
    if count_here() >= 2 then
      start_round()
    else
      if f - waitShown >= 40 then
        waitShown = f
        -- Players who are still on their way into the level count too.
        local n = 0
        for p = 0, 15 do
          if game.has_player(p) then n = n + 1 end
        end
        for p = 0, 15 do
          if here[p] and n < 2 then game.show(p, "TAG: 2 PLAYERS", 60) end
        end
      end
      return
    end
  end
  if phase ~= "end" and count_here() < 2 then
    start_round()
    return
  end
  local t = f - phaseFrom
  if phase == "ready" then
    mark(it)
    local left = seconds(READY_FRAMES - t)
    if t >= READY_FRAMES then
      game.freeze(it, false)
      game.sound(-1, "checkpoint")
      phase = "play"
      phaseFrom = f
      t = 0
    else
      if t % 20 == 0 then game.sound(-1, "tick") end
      for p = 0, 15 do
        if here[p] then game.show(p, (p == it and "YOU ARE IT  " or "READY  ") .. left, 10) end
      end
    end
  end
  if phase == "play" and t >= round_frames() then
    end_round()
  elseif phase == "play" then
    itTime[it] = (itTime[it] or 0) + 1
    mark(it)
    -- The last 5 seconds tick.
    local left = round_frames() - t
    if left <= 100 and left % 20 == 0 then game.sound(-1, "tick") end
    for q = 0, 15 do
      if here[q] and q ~= it and not (q == passedBy and f < safeUntil) and near(it, q) then
        passedBy = it
        safeUntil = f + IMMUNE_FRAMES
        it = q
        burst(q, "burst")
        game.sound(q, "bad")
        game.sound(passedBy, "good")
        break
      end
    end
    for p = 0, 15 do
      if here[p] then
        if p == it then
          game.show(p, "YOU ARE IT", 10)
        elseif p == passedBy and f < safeUntil then
          game.show(p, "SAFE", 10)
        else
          game.show(p, "")
        end
      end
    end
    if f % 10 == 0 then board() end
  elseif phase == "end" then
    mark(nil)
    for p = 0, 15 do
      if here[p] then game.show(p, p == loser and "YOU LOSE" or "ROUND OVER", 10) end
    end
    if t >= END_FRAMES then
      start_round()
    end
  end
end

-- ---- The bots (game.bot): the Debug menu's Bots setting has the computer play every player.

local botAt, botStuck, botGoal, home = {}, {}, {}, nil

-- True when a glove can walk this way: ground ahead, neither far below nor far above.
local function open_way(x, y, z, dx, dz)
  for d = 40, 80, 40 do
    local g = game.ground(x + dx * d, y + 60, z + dz * d)
    if not g or g < y - 70 then return false end
  end
  return true
end

-- Bot p walks toward x, z, around drops. A bot that gets stuck goes sideways and jumps for a moment.
local function bot_go(p, x, z, buttons)
  local f = game.frame()
  local ax, ay, az = game.pos(p)
  if not ax then return end
  local far = math.sqrt((x - ax) ^ 2 + (z - az) ^ 2) + 0.01
  local dx, dz, turn = (x - ax) / far, (z - az) / far, 0
  if (f + p) % 10 == 0 then
    local was = botAt[p]
    if was and (ax - was[1]) ^ 2 + (az - was[2]) ^ 2 < 100 and far > 30 then
      botStuck[p] = {f + 20, (f // 40 + p) % 2 == 0 and 1.4 or -1.4}
    end
    botAt[p] = {ax, az}
  end
  local s = botStuck[p]
  if s and f < s[1] then
    turn = s[2]
    if f % 14 < 6 then buttons = 0x8000 end
  end
  for i = 0, 6 do
    local a = turn + (i + 1) // 2 * (i % 2 == 0 and 0.6 or -0.6)
    local wx, wz = dx * math.cos(a) - dz * math.sin(a), dx * math.sin(a) + dz * math.cos(a)
    local open = open_way(ax, ay, az, wx, wz)
    if i == 0 or open then game.walk(p, ax + wx * 100, az + wz * 100, buttons or 0) end
    if open then break end
  end
end

-- A place around the level's start to walk to, a new one every few seconds.
local function bot_roam(p, r)
  local f = game.frame()
  local g = botGoal[p]
  if not g or f > g[3] then
    g = {home[1] + game.random(2 * r) - r, home[2] + game.random(2 * r) - r, f + 60 + game.random(80)}
    botGoal[p] = g
  end
  return g[1], g[2]
end

-- The nearest player to p that ok(q) allows, and how far away.
local function bot_nearest(p, ok)
  local best, far
  local x, y, z = game.pos(p)
  for q = 0, 15 do
    local a, b, c = game.pos(q)
    if q ~= p and a and x and ok(q) then
      local d = math.sqrt((a - x) ^ 2 + 4 * (b - y) ^ 2 + (c - z) ^ 2)
      if not far or d < far then best, far = q, d end
    end
  end
  return best, far
end

-- Bot p runs from player q, and back toward the start when it's far from there.
local function bot_flee(p, q, r)
  local x, _, z = game.pos(p)
  local a, _, c = game.pos(q)
  local d = math.sqrt((x - a) ^ 2 + (z - c) ^ 2) + 1
  local gx, gz = bot_roam(p, r)
  bot_go(p, x + (x - a) / d * 200 + (gx - x) * 0.4, z + (z - c) / d * 200 + (gz - z) * 0.4,
    game.frame() % 40 < 5 and 0x8000 or 0)
end

local function bots()
  local f = game.frame()
  for p = 0, 15 do
    if here[p] and game.bot(p) and not game.dying(p) then
      if not home then
        local x, _, z = game.pos(p)
        home = {x, z}
      end
      local chaser, far
      if it and it ~= p then chaser, far = bot_nearest(p, function(q) return q == it end) end
      if it == p and phase == "play" then
        local q, d = bot_nearest(p, function(q) return here[q] and not (q == passedBy and f < safeUntil) end)
        if q then
          local x, _, z = game.pos(q)
          bot_go(p, x, z, d < 70 and f % 16 < 5 and 0x8000 or 0)
        end
      elseif chaser and phase ~= "end" and far < 250 then
        bot_flee(p, chaser, 350)
      else
        bot_go(p, bot_roam(p, 350))
      end
    end
  end
end

do
  local rules = on_frame
  function on_frame()
    rules()
    bots()
  end
end
