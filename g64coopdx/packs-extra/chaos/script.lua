-- Chaos: every 30 seconds a new random effect changes the game. Its name shows on the screen while it lasts.
--
-- The first effect starts after GRACE frames. Each lasts EVERY frames, until the next one, except First Person,
-- which lasts SHORT frames. The effect of each turn comes from the session's seed (game.seed), the level and the
-- turn's number: every machine picks the same, and another session gets other effects. The same effect never comes
-- twice in a row.
-- The effects:
--   Low Gravity     the level's gravity is half
--   Reversed Stick  the stick and the d-pad point the other way
--   First Person    everyone sees from their own glove's eyes
--   Fast Enemies    the enemies run twice as fast
--   Slippery Floor  every ground is as slippery as ice
--   Big Glove       every glove gets the Hercules spell
-- A small or a large level isn't an effect: the map scaler can only change the scale when the level starts again.

local GRACE = 200   -- frames before the first effect, 20 a second
local EVERY = 600   -- frames between two effects: 30 seconds
local SHORT = 300   -- frames that First Person lasts: 15 seconds

local EFFECTS = {
  {name = "Low Gravity", set = function(on) game.low_gravity(on) end},
  {name = "Reversed Stick", set = function(on) game.reverse_stick(on) end},
  {name = "First Person", frames = SHORT, set = function(on) game.first_person(on and "always" or "off") end},
  {name = "Fast Enemies", set = function(on) game.fast_enemies(on) end},
  {name = "Slippery Floor", set = function(on) game.slippery(on) end},
  {name = "Big Glove", glove = true, set = function() end},
}

local MASK = 0xFFFFFFFF

-- A whole number of 32 bits from three others: the same on every machine.
local function mix(a, b, c)
  local h = (a ~ (b * 0x9E3779B1) ~ (c * 0x85EBCA77)) & MASK
  h = ((h ~ (h >> 16)) * 0x7FEB352D) & MASK
  h = ((h ~ (h >> 15)) * 0x846CA68B) & MASK
  return h ~ (h >> 16)
end

-- The effect of turn k: 1 to #EFFECTS, never the one of turn k - 1.
local function effect_of(k)
  local pick = mix(game.seed(), game.level(), k) % #EFFECTS + 1
  if k > 0 then
    local before = mix(game.seed(), game.level(), k - 1) % #EFFECTS + 1
    if pick == before then
      pick = pick % #EFFECTS + 1
    end
  end
  return pick
end

local current        -- the effect that is on, or nil
local turn = -1      -- its turn

-- The effect that should be on at frame f, its turn and the frames it has left.
local function wanted(f)
  if f < GRACE then
    return nil, -1, 0
  end
  local k = (f - GRACE) // EVERY
  local into = (f - GRACE) % EVERY
  local e = effect_of(k)
  local length = EFFECTS[e].frames or EVERY
  if into >= length then
    return nil, k, 0
  end
  return e, k, length - into
end

local function give_glove(left)
  for p = 0, 15 do
    if game.has_player(p) then
      game.big_glove(p, left)
    end
  end
end

function on_join(p)
  game.show(p, "Chaos", 60)
end

function on_frame()
  local f = game.frame()
  local e, k, left = wanted(f)
  if e ~= current or k ~= turn then
    if current then
      EFFECTS[current].set(false)
    end
    current, turn = e, k
    if current then
      EFFECTS[current].set(true)
    end
  end
  if current then
    -- The name shows on every screen while the effect lasts. A player who comes in later sees it too, and gets the
    -- big glove. A spell that is on already stays as it is.
    if left % 10 == 0 then
      local show = left < 20 and left or 20
      for p = 0, 15 do
        if game.has_player(p) then
          game.show(p, EFFECTS[current].name, show)
        end
      end
    end
    if EFFECTS[current].glove and left % 10 == 0 then
      give_glove(left)
    end
  end
end
