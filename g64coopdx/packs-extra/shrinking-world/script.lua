-- Shrinking World: the level gets smaller every minute. The last player standing wins. Alone, survive as long as
-- you can.
--
-- A round lasts ROUND frames. At its end the script asks for the session's scale STEP hundredths smaller, down to
-- SMALLEST, with game.set_scale. Every level of the session then starts again at the new scale: everyone goes back to
-- the level's start. The map scaler can't change the scale of a level that runs. At SMALLEST the rounds go on and the
-- level stays as it is.
-- With two or more players in the level, each has LIVES lives for the whole match. A player who has lost them all is
-- out. When at most one player is left who isn't out, that player wins. A new match starts at the normal size.
-- Alone, one death ends the run. The time you lasted shows, with your best of the session. A new run starts at the
-- normal size.
-- What must last from one start of the level to the next is in the session's values:
--   0 and 1: each player's deaths in this match, 4 bits each (players 0 to 7, then 8 to 15)
--   2: the best run alone, in seconds
--   3: the rounds of this match that have ended

-- The levels it plays in: the worlds' three levels, by number. Hubs, bosses and bonus levels play as usual.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local ROUND = 1200    -- frames in a round: a minute, 20 frames a second
local STEP = 10       -- how much smaller each round makes the level, in hundredths
local SMALLEST = 30   -- the smallest scale, in hundredths
local LIVES = 3
local SHOW_END = 100  -- frames the end of a match shows before the next one

local on = LEVELS[game.level()] ~= nil
local deaths = {}     -- by player, this match
local rounds = game.session(3)
local roundStart = 0  -- the frame at which this round started
local asked = false   -- the end of this round has been asked for
local ended           -- the frame at which the match ended, while its end shows
local endText = ""

for p = 0, 15 do
  deaths[p] = (game.session(p < 8 and 0 or 1) >> (4 * (p % 8))) & 15
end

local function scale_now()
  local x = game.scale()
  return x
end

local function clock(seconds)
  return string.format("%d:%02d", seconds // 60, seconds % 60)
end

-- The seconds this match has lasted.
local function seconds()
  return (rounds * ROUND + (game.frame() - roundStart)) // 20
end

local function players()
  local n, alive, last = 0, 0, nil
  for p = 0, 15 do
    if game.has_player(p) then
      n = n + 1
      if deaths[p] < LIVES then
        alive = alive + 1
        last = p
      end
    end
  end
  return n, alive, last
end

local function show_all(text, frames)
  for p = 0, 15 do
    if game.has_player(p) then
      game.show(p, text, frames)
    end
  end
end

-- A new match: the deaths and rounds go back to 0, and the level to its normal size.
local function new_match()
  game.add_session(0, -game.session(0))
  game.add_session(1, -game.session(1))
  game.add_session(3, -game.session(3))
  for p = 0, 15 do
    deaths[p] = 0
  end
  rounds = 0
  roundStart = game.frame()
  asked = false
  ended = nil
  if scale_now() ~= 100 then
    game.set_scale(100)
  else
    for p = 0, 15 do
      if game.has_player(p) then
        game.to_start(p)
      end
    end
  end
end

local function end_match(text)
  ended = game.frame()
  endText = text
  show_all(text, SHOW_END)
end

function on_join(p)
  if on then
    game.show(p, "Shrinking World", 60)
  end
end

function on_death(p)
  if not on or ended then
    return
  end
  local n = players()
  if n <= 1 then
    -- Alone: the run is over.
    local t, best = seconds(), game.session(2)
    if t > best then
      game.add_session(2, t - best)
      best = t
    end
    end_match("Time " .. clock(t) .. "  Best " .. clock(best))
    return
  end
  if deaths[p] < LIVES then
    deaths[p] = deaths[p] + 1
    game.add_session(p < 8 and 0 or 1, 1 << (4 * (p % 8)))
  end
end

function on_frame()
  if not on then
    return
  end
  local f = game.frame()
  if ended then
    if f - ended >= SHOW_END then
      new_match()
    end
    return
  end
  local n, alive, last = players()
  if n >= 2 and alive <= 1 then
    end_match(last and ("Player " .. (last + 1) .. " wins") or "Nobody wins")
    return
  end
  local size = scale_now()
  if f - roundStart >= ROUND and not asked then
    game.add_session(3, 1)
    if size > SMALLEST then
      -- The level starts again at the smaller scale, and the script with it.
      local want = size - STEP
      if want < SMALLEST then
        want = SMALLEST
      end
      game.set_scale(want)
      asked = true
    else
      rounds = rounds + 1
      roundStart = f
    end
  end
  if f % 10 == 0 then
    local left = (ROUND - (f - roundStart)) // 20
    for p = 0, 15 do
      if game.has_player(p) then
        local text = "Size " .. size .. "%"
        if size > SMALLEST then
          text = text .. "  Shrinks " .. clock(left < 0 and 0 or left)
        end
        if n <= 1 then
          text = text .. "  Time " .. clock(seconds())
        elseif deaths[p] >= LIVES then
          text = text .. "  Out"
        else
          text = text .. "  Lives " .. (LIVES - deaths[p])
        end
        game.show(p, text, 15)
      end
    end
  end
end
