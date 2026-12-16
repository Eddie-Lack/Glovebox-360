-- Hot Floor: the floor is lava. Ground you stand on for 2 seconds hurts your glove. Keep moving.
--
-- A glove on the ground has a spot: where it stood when it came down or last moved on. A glove that stays on the
-- ground within NEAR of its spot for the stand time (hold()) is hurt by one point, by the game's own rules. Its spot
-- then starts again where it is: the stand time there hurts it again. A glove that leaves the ground, or moves more
-- than NEAR from its spot, gets a new spot.
-- WARN frames before the hurt, the player's screen shows "Hot!". With a stand time of 1 second, it shows for half of
-- it.
-- A glove that is back from a death has GRACE frames before the floor counts again.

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
local GRACE = 60  -- frames after a glove is back from a death before the floor counts

-- Frames on one spot before a hurt: the option STAND TIME, 2 seconds unless the host sets it.
local function hold()
  return game.option(0, "STAND TIME", 2, 1, 10, 1, "S") * 20
end

local on = LEVELS[game.level()] ~= nil
local spot = {}   -- by player: {x, y, z, frames}
local died = {}   -- by player: true from a death until the glove is back
local graceUntil = {}

local function forget(p)
  spot[p] = nil
end

function on_join(p)
  if on then
    game.show(p, "Hot Floor", 60)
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
      if not x or game.dying(p) or not game.on_ground(p) or game.frame() < (graceUntil[p] or 0) then
        forget(p)
      else
        local s = spot[p]
        if s then
          local dx, dy, dz = x - s[1], y - s[2], z - s[3]
          if dx * dx + dy * dy + dz * dz > NEAR * NEAR then
            s = nil
          end
        end
        if not s then
          s = {x, y, z, 0}
          spot[p] = s
        end
        s[4] = s[4] + 1
        local h = hold()
        local warn = math.min(WARN, h // 2)
        if s[4] == h - warn then
          game.show(p, "Hot!", warn)
        end
        if s[4] >= h then
          game.hurt(p)
          spot[p] = {x, y, z, 0}
        end
      end
    end
  end
end
