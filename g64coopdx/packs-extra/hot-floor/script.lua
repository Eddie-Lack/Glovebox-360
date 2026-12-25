-- Hot Floor: the floor is lava. Ground you stand on for 2 seconds hurts your glove. Keep moving.
--
-- A glove on the ground has a spot: where it stood when it came down or last moved on. It also has heat: one for each
-- frame that it is on the ground within NEAR of its spot. At the stand time (hold()) the glove is hurt by one point, by
-- the game's own rules. After AFTER_HURT frames its heat starts again at 0.
-- A glove on the ground more than NEAR from its spot gets a new one, and loses WALK_COOL heat for each unit between
-- them: a walk cools the glove, and short stops add up. In the air it keeps its spot and loses AIR_COOL a frame: a hop
-- on the spot doesn't save it.
-- From half of the stand time on, sparks fly at the glove's feet. WARN frames before the hurt, the player's screen
-- shows "Hot!", with ticks. With a stand time of 1 second, it shows for half of it.
-- A glove that comes into the level or is back from a death has GRACE frames before the floor counts.

-- The levels with a hot floor: the worlds' three levels, by number. Hubs, bosses and bonus levels play as usual.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local WARN = 20   -- frames before the hurt that "Hot!" shows, 20 a second
local NEAR = 40   -- how far a glove may move and stay on its spot
local GRACE = 60  -- frames after a glove comes into play before the floor counts
local AFTER_HURT = 50  -- frames after a hurt before the floor counts: the game itself spares a glove then
local WALK_COOL = 0.5
local AIR_COOL = 0.5

-- Frames on one spot before a hurt: the option STAND TIME, 2 seconds unless the host sets it.
local function hold()
  return game.option(0, "STAND TIME", 2, 1, 10, 1, "S") * 20
end

local on = LEVELS[game.level()] ~= nil
local spot = {}   -- by player: {x, y, z, heat, hot}. hot is true while "Hot!" shows
local died = {}   -- by player: true from a death until the glove is back
local graceUntil = {}

local function forget(p)
  spot[p] = nil
end

function on_join(p)
  if on then
    game.show(p, "Hot Floor", 60)
    game.tips(false)
    graceUntil[p] = game.frame() + GRACE
  end
end

function on_leave(p)
  forget(p)
  died[p] = nil
  graceUntil[p] = nil
end

function on_death(p)
  forget(p)
  died[p] = true
end

-- One frame of player p's heat, with the glove at x, y, z.
local function heat(p, x, y, z)
  local s = spot[p]
  if game.on_ground(p) then
    if not s then
      s = {x, y, z, 0}
      spot[p] = s
    end
    local d = ((x - s[1]) ^ 2 + (y - s[2]) ^ 2 + (z - s[3]) ^ 2) ^ 0.5
    if d > NEAR then
      s[1], s[2], s[3], s[4] = x, y, z, math.max(s[4] - d * WALK_COOL, 0)
    end
    s[4] = s[4] + 1
  elseif s then
    s[4] = math.max(s[4] - AIR_COOL, 0)
  else
    return
  end
  local h = hold()
  local warn = math.min(WARN, h // 2)
  local hot = s[4] >= h - warn
  if hot and not s.hot then
    game.show(p, "Hot!", warn * 2)
  elseif s.hot and not hot then
    game.show(p, "")
  end
  s.hot = hot
  local f = game.frame()
  if s[4] >= h / 2 and game.on_ground(p) then
    if f % 4 == 0 then
      game.effect("sparkles", x, y, z)
    end
    if hot and f % 5 == 0 then
      game.sound(p, "tick")
    end
  end
  if s[4] >= h then
    game.hurt(p)
    game.effect("burst", x, y, z)
    spot[p] = nil
    graceUntil[p] = f + AFTER_HURT
    game.show(p, "")
  end
end

-- The computer's players (the Debug menu's Bots). In Atlantis 1 they walk its way from the start to the exit, x, y and
-- z of each place, and jump where they come no nearer. In the other levels they wander by themselves.
-- Each stops for a moment at every place, a later player for longer.
local ROUTE = {
  {-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}, {-40, 130, -1547}, {190, 153, -1775},
  {60, 153, -2016}, {-60, 153, -2256}, {80, 205, -2534}, {80, 211, -2691},
}
local bot = {}      -- by player: the place it walks to, how near it came, and the frames since

local function run_bots()
  for p = 0, 15 do
    if game.level() == 10 and game.has_player(p) and game.bot(p) then
      local x, y, z = game.pos(p)
      local b = bot[p]
      if not y or game.dying(p) then
        bot[p] = nil
        game.press(p)
      else
        if not b then
          -- At the start, or back from a death: the first place that is still ahead.
          b = {at = 1, near = 1e9, stuck = 0, wait = 0}
          bot[p] = b
          while b.at < #ROUTE and ROUTE[b.at][3] > z + 60 do
            b.at = b.at + 1
          end
        end
        local r = ROUTE[b.at]
        local d = ((r[1] - x) ^ 2 + (r[3] - z) ^ 2) ^ 0.5
        if d < b.near - 8 then
          b.near, b.stuck = d, 0
        else
          b.stuck = b.stuck + 1
        end
        if d < 45 and math.abs(r[2] - y) < 70 then
          game.press(p)
          b.wait = b.wait + 1
          if b.wait > p % 4 * 12 then
            -- At the exit the bot walks to and fro.
            b.at, b.near, b.stuck, b.wait = b.at < #ROUTE and b.at + 1 or b.at - 1, 1e9, 0, 0
          end
        else
          -- A jump, and a second one in the air.
          local c = game.frame() % 40
          local jump = b.stuck > 8 or r[2] > y + 25 and d < 200
          game.walk(p, r[1], r[3], jump and (c < 8 or c >= 12 and c < 18) and 0x8000 or 0)
        end
      end
    end
  end
end

function on_frame()
  if not on then
    return
  end
  for p = 0, 15 do
    if game.has_player(p) then
      local x, y, z = game.pos(p)
      if died[p] and not game.dying(p) then
        died[p] = nil
        graceUntil[p] = game.frame() + GRACE
      end
      if not x or game.dying(p) or game.frame() < (graceUntil[p] or 0) then
        forget(p)
      else
        heat(p, x, y, z)
      end
    end
  end
  run_bots()
end
