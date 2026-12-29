-- Hot Potato: one player's ball is the potato. It glows red, that player's glove carries it, and a timer runs.
-- The potato goes to another player when it, or the glove of the player who has it, touches that player's glove, or
-- when the glove touches that player's ball. When the timer runs out, the player who has the potato loses.
-- The first timer starts START_WAIT frames after the first glove came into the level.
--
-- The timer is a random time from the options SHORTEST TIMER to LONGEST TIMER, from the script's random numbers:
-- the same on every machine. After a pass, the potato can't go straight back to the player who passed it for BACK frames.
-- Alone in the level, a player who loses gives up a life and the glove dies. With two or more players, a player who
-- loses is out: the glove turns gray and stands still, and the player watches the one who has the potato. The last
-- player in wins, and a new round starts with everyone in it after ROUND_WAIT frames.
-- A new timer starts LOSS_WAIT frames after each loss, with the potato on a random player who is still in.
-- While the timer runs, its seconds left show over the potato, and it ticks: the holder hears each tick, the others
-- those of the last 5 seconds. The board shows who has the potato, who is in and who is out (X).
-- The level's exits are shut during a round: an exit takes everyone along and would bring back those who are out.

-- The pause menu has no Checkpoint: it would take a player away from the others at once.
game.pause_row("checkpoint", false)
-- Mr Tip's box would cover the screen.
game.tips(false)

-- The timer's range in frames: the options SHORTEST TIMER and LONGEST TIMER, 20 and 40 seconds unless the host sets
-- them. When the shortest is longer than the longest, they swap.
local function timer_range()
  local a = game.option(0, "SHORTEST TIMER", 20, 5, 120, 5, "S") * 20
  local b = game.option(1, "LONGEST TIMER", 40, 5, 120, 5, "S") * 20
  if a > b then
    a, b = b, a
  end
  return a, b
end
local BACK = 40
local TOUCH = 40            -- how near counts as a touch
local ROUND_WAIT = 200
local LOSS_WAIT = 50
local START_WAIT = 60
local BALL_UP = 45          -- how high over its player's glove the potato is put: the glove catches it
local RED = 0xFF2010

local holder                -- the player who has the potato
local timer = 0             -- frames left
local from, fromUntil       -- the player who passed it last, and until when it can't go back
local out = {}              -- by player: true when out of this round
local winner, waitUntil     -- the last round's winner, and when the next round starts
local playedWith = 0        -- the most players in this round
local here = {}             -- the players whose gloves are in the level
local startAt               -- when the first timer starts
local loser, lossUntil      -- who lost last, and when the next timer starts

local function inside()
  local list = {}
  for p = 0, 15 do
    if here[p] and not out[p] then
      list[#list + 1] = p
    end
  end
  return list
end

local function give(p)
  if holder and holder ~= p then
    game.tint_ball(holder)
    game.ball_text(holder, "")
  end
  holder = p
  if p then
    game.tint_ball(p, RED)
    for q = 0, 15 do
      if out[q] then
        game.watch(q, p)
      end
    end
  end
end

-- The potato comes to its player's glove. A ball that the glove holds stays in it.
local function carry()
  local x, y, z = game.pos(holder)
  if x and not game.dying(holder) then
    game.ball_place(holder, x, y + BALL_UP, z)
  end
end

local function effect(p, kind)
  local x, y, z = game.pos(p)
  if x then
    game.effect(kind, x, y + 10, z)
  end
end

local function new_timer()
  local list = inside()
  if #list == 0 then
    give(nil)
    return
  end
  give(list[game.random(#list)])
  timer = game.random(timer_range())
  from = nil
end

local function near(ax, ay, az, bx, by, bz)
  if not ax or not bx then
    return false
  end
  local dx, dy, dz = ax - bx, ay - by, az - bz
  return dx * dx + dy * dy + dz * dz < TOUCH * TOUCH
end

-- True when player a's glove or ball touches player b's glove, or a's glove touches b's ball. Two balls that touch
-- don't count: every ball starts at the level's start.
local function touches(a, b)
  local ax, ay, az = game.pos(a)
  local bx, by, bz = game.pos(b)
  local cx, cy, cz = game.ball_pos(a)
  local ex, ey, ez = game.ball_pos(b)
  return near(ax, ay, az, bx, by, bz) or near(ax, ay, az, ex, ey, ez) or near(cx, cy, cz, bx, by, bz)
end

local function seconds(f)
  return (f + 19) // 20
end

local function status()
  for p = 0, 15 do
    if here[p] then
      local text = "Potato  " .. seconds(timer)
      if winner then
        text = winner == p and "Winner YOU" or "Winner"
      elseif loser then
        text = loser == p and "Out YOU" or "Out"
      elseif out[p] then
        text = "Out   " .. text
      elseif holder == p then
        text = "Potato YOU  " .. seconds(timer)
      end
      if holder or winner or loser then
        game.show(p, text, 12)
      end
    end
  end
end

-- The board: who has the potato, then the players who are in, then those who are out. 7 fit.
local function board()
  local lines = {}
  for pass = 1, 2 do
    for p = 0, 15 do
      if here[p] and (out[p] == true) == (pass == 2) then
        lines[#lines + 1] = (out[p] and "X  {" or "   {") .. p .. "}"
      end
    end
  end
  game.board(1, holder and "POTATO  {" .. holder .. "}  " .. seconds(timer) or "POTATO")
  for i = 1, 7 do
    game.board(i + 1, playedWith >= 2 and lines[i] or "")
  end
end

-- Everyone is back in.
local function all_in()
  for p = 0, 15 do
    if out[p] then
      game.set_out(p, false)
      game.watch(p)
    end
  end
  out = {}
end

local function win(p)
  winner = p
  give(nil)
  for q = 0, 15 do
    if out[q] then
      game.watch(q, p)
    end
  end
  waitUntil = game.frame() + ROUND_WAIT
  loser = nil
  game.hud_clear()
  game.hud_text(-1, 160, 72, "{" .. p .. "}")
  game.sound(-1, "life")
  effect(p, "stars")
  game.lock_exit(false)
end

local function lose(p)
  local count = 0
  for q = 0, 15 do
    if game.has_player(q) then
      count = count + 1
    end
  end
  if playedWith < 2 and count < 2 then
    -- Alone: a life.
    effect(p, "explosion")
    game.sound(-1, "boom")
    game.take_life(p)
    game.kill(p)
    new_timer()
    return
  end
  out[p] = true
  give(nil)
  game.set_out(p, true)
  effect(p, "explosion")
  game.sound(-1, "boom")
  loser, lossUntil = p, game.frame() + LOSS_WAIT
  game.hud_clear()
  game.hud_text(-1, 160, 72, "{" .. p .. "}")
end

function on_join(p)
  here[p] = true
  startAt = startAt or game.frame() + START_WAIT
end

function on_leave(p)
  if out[p] then
    game.set_out(p, false)
    game.watch(p)
  end
  here[p] = nil
  out[p] = nil
  if holder == p then
    -- The next player in this place has a ball of its own color.
    game.tint_ball(p)
    game.ball_text(p, "")
    holder = nil
    new_timer()
  end
end

-- The potato ticks each second, twice a second in the last 10 and four times in the last 5.
local function tick()
  local every = timer <= 100 and 5 or timer <= 200 and 10 or 20
  if timer <= 0 or timer % every ~= 0 then
    return
  end
  for p = 0, 15 do
    if here[p] and (p == holder or timer <= 100 and timer % 20 == 0) then
      game.sound(p, "tick")
    end
  end
end

function on_frame()
  local f = game.frame()
  if not startAt or f < startAt then
    return
  end
  local list = inside()
  if #list > playedWith then
    playedWith = #list
  end
  if winner then
    if f >= waitUntil then
      winner = nil
      all_in()
      playedWith = 0
      game.hud_clear()
      new_timer()
    end
  elseif loser and f < lossUntil then
    -- The loss stays on the screens for a moment.
  elseif playedWith >= 2 and #list <= 1 then
    -- One player is left in, or the round lost its players.
    if #list == 1 then
      win(list[1])
    else
      all_in()
      playedWith = 0
    end
  else
    if loser or not holder or not here[holder] then
      loser = nil
      game.hud_clear()
      new_timer()
      if not holder then
        return
      end
    end
    game.lock_exit(#list >= 2)
    if not game.dying(holder) then
      for i = 1, #list do
        local q = list[i]
        if q ~= holder and not game.dying(q) and not (q == from and f < fromUntil) and touches(holder, q) then
          from, fromUntil = holder, f + BACK
          give(q)
          effect(q, "burst")
          game.sound(q, "bad")
          game.sound(from, "good")
          break
        end
      end
    end
    carry()
    timer = timer - 1
    tick()
    if timer <= 0 then
      lose(holder)
    end
    -- The potato's seconds left, over the potato.
    if holder and timer > 0 then
      game.ball_text(holder, "" .. seconds(timer), 2)
    end
  end
  if f % 10 == 0 then
    status()
    board()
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
    if here[p] and game.bot(p) and not game.dying(p) and not out[p] then
      if not home then
        local x, _, z = game.pos(p)
        home = {x, z}
      end
      local chaser, far
      if holder and holder ~= p then chaser, far = bot_nearest(p, function(q) return q == holder end) end
      if holder == p then
        local q, d = bot_nearest(p, function(q)
          return here[q] and not out[q] and not (q == from and f < fromUntil)
        end)
        if q then
          local x, _, z = game.pos(q)
          bot_go(p, x, z, d < 70 and f % 16 < 5 and 0x8000 or 0)
        end
      elseif chaser and far < 250 then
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
