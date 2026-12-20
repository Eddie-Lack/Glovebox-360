-- Hot Potato: one player's ball is the potato. It glows red, and a timer runs. The potato goes to another player
-- when it, or the glove of the player who has it, touches that player's glove, or when the glove touches that
-- player's ball. When the timer runs out, the player who has the potato loses.
--
-- The timer is a random time from the options SHORTEST TIMER to LONGEST TIMER, from the script's random numbers:
-- the same on every machine. After a pass, the potato can't go straight back to the player who passed it for BACK frames.
-- Alone in the level, a player who loses gives up a life and the glove dies. With two or more players, a player who
-- loses is out: out of the game, but still in the level. The last player in wins, and a new round starts with
-- everyone in it after ROUND_WAIT frames.
-- A new timer starts after each loss, with the potato on a random player who is still in.
-- While the timer runs, its seconds left show over the potato.

-- The pause menu has no Checkpoint: it would take a player away from the others at once.
game.pause_row("checkpoint", false)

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
local RED = 0xFF2010

local holder                -- the player who has the potato
local timer = 0             -- frames left
local from, fromUntil       -- the player who passed it last, and until when it can't go back
local out = {}              -- by player: true when out of this round
local winner, waitUntil     -- the last round's winner, and when the next round starts
local playedWith = 0        -- the most players in this round

local function inside()
  local list = {}
  for p = 0, 15 do
    if game.has_player(p) and not out[p] then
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

local function name(p)
  if not p then
    return "-"
  end
  return "P" .. (p + 1)
end

local function status()
  for p = 0, 15 do
    if game.has_player(p) then
      local text
      if winner then
        text = "Winner " .. name(winner)
      elseif out[p] then
        text = "Out   Potato " .. name(holder) .. "  " .. seconds(timer)
      elseif holder == p then
        text = "Potato YOU  " .. seconds(timer)
      elseif holder then
        text = "Potato " .. name(holder) .. "  " .. seconds(timer)
      end
      if text then
        game.show(p, text, 30)
      end
    end
  end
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
    game.take_life(p)
    game.kill(p)
    new_timer()
    return
  end
  out[p] = true
  local list = inside()
  if #list <= 1 then
    winner = list[1] or p
    give(nil)
    waitUntil = game.frame() + ROUND_WAIT
  else
    new_timer()
  end
end

function on_leave(p)
  out[p] = nil
  if holder == p then
    holder = nil
    new_timer()
  end
end

function on_frame()
  local list = inside()
  if #list > playedWith then
    playedWith = #list
  end
  if winner then
    if game.frame() >= waitUntil then
      winner = nil
      out = {}
      playedWith = 0
      new_timer()
    end
    if game.frame() % 10 == 0 then
      status()
    end
    return
  end
  if not holder or not game.has_player(holder) then
    new_timer()
    if not holder then
      return
    end
  end
  -- Two or more players left in a round that lost its players: the round is won.
  if playedWith >= 2 and #list == 1 then
    winner = list[1]
    give(nil)
    waitUntil = game.frame() + ROUND_WAIT
    return
  end
  if not game.dying(holder) then
    for i = 1, #list do
      local q = list[i]
      if q ~= holder and not game.dying(q) and not (q == from and game.frame() < fromUntil) and
          touches(holder, q) then
        from, fromUntil = holder, game.frame() + BACK
        give(q)
        break
      end
    end
  end
  timer = timer - 1
  if timer <= 0 then
    lose(holder)
  end
  -- The potato's seconds left, over the potato.
  if holder and timer > 0 then
    game.ball_text(holder, "" .. seconds(timer), 2)
  end
  if game.frame() % 10 == 0 then
    status()
  end
end
