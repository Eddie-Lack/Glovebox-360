-- Hot Floor: the floor is lava. Ground you stand on for 2 seconds hurts your glove. Keep moving.
--
-- A glove on the ground has a spot: where it stood when it came down or last moved on. A glove that stays on the
-- ground within NEAR of its spot for HOLD frames is hurt by one point, by the game's own rules. Its spot then starts
-- again where it is: HOLD more frames there hurt it again. A glove that leaves the ground, or moves more than NEAR
-- from its spot, gets a new spot.
-- WARN frames before the hurt, the player's screen shows "Hot!".

-- The levels with a hot floor: the worlds' three levels, by number. Hubs, bosses and bonus levels play as usual.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local HOLD = 40   -- frames on one spot before a hurt, 20 a second
local WARN = 20   -- frames before the hurt that "Hot!" shows
local NEAR = 40   -- how far a glove may move and stay on its spot

local on = LEVELS[game.level()] ~= nil
local spot = {}   -- by player: {x, y, z, frames}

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
end

function on_death(p)
  forget(p)
end

function on_frame()
  if not on then
    return
  end
  for p = 0, 15 do
    if game.has_player(p) then
      local x, y, z = game.pos(p)
      if not x or game.dying(p) or not game.on_ground(p) then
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
        if s[4] == HOLD - WARN then
          game.show(p, "Hot!", WARN)
        end
        if s[4] >= HOLD then
          game.hurt(p)
          spot[p] = {x, y, z, 0}
        end
      end
    end
  end
end
