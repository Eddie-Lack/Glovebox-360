-- Clones: dark copies of your glove follow your path, one after another. A clone that touches you kills you.
-- Take every purple garib: the clones go away, and the level's exit opens.
--
-- Each player has their own clones. They follow that player's path and touch only that player.
-- Your clones start once you have moved AWAY from where you came into play (the level's start or a checkpoint), and
-- follow CLONE_DELAYS frames behind you. A death removes your clones. They start again, one after another, once you
-- are back and have moved away again.
-- The screen shows the purple garibs taken and your lives, and below them how far your nearest clone is, in meters of
-- 20 units.
-- Each player has the lives (max_lives()) in a level. Every death takes one. With none left, you start the level
-- again with all your lives: back to its first checkpoint. The purple garibs that anyone took stay taken.
-- The purple garibs are the same for every player: some of the level's own garibs (purple_garibs()), chosen with the
-- script's random numbers, which are the same on every machine. Anyone can take them. When all are taken, every clone
-- goes away. When the host changes their number, garibs that nobody took become purple or lose their color.

-- The levels with clones: the worlds' three levels, by number.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local CLONE_DELAYS = {80, 140, 200}  -- frames behind the player, 20 a second
local TOUCH = 22                      -- how near a clone kills
local AWAY = 60                       -- how far a glove moves from where it came into play before its clones start
local PURPLE_COLOR = 0xB040FF
local OWN_COLOR = 0xFFFFFF            -- a garib's own colors
local METER = 20                      -- game units in a meter on the screen
local NEAR = 10                       -- meters: nearer than this, the nearest clone's distance shows four times a second

-- Each player's lives in a level: the option LIVES, 3 unless the host sets it.
local function max_lives()
  return game.option(0, "LIVES", 3, 1, 9)
end

-- The purple garibs: the option PURPLE GARIBS, 6 unless the host sets it. A level has at most a quarter of its garibs
-- purple.
local function purple_garibs()
  return game.option(1, "PURPLE GARIBS", 6, 1, 12)
end

local on = LEVELS[game.level()] ~= nil
local purple            -- the purple garibs' numbers, once chosen
local pool              -- the garibs that may be purple: the first `picked` have been picked
local picked = 0
local taken = {}        -- by garib number
local takenCount = 0
local done = false
local deaths = {}       -- by player: the deaths since the player's lives were full
local back = {}         -- true while a player's clones are set; false after a death until the glove is back
local restart = {}      -- true when a player has no lives left and starts the level again once back
local from = {}         -- where a player's glove came into play, until it has moved AWAY

local function first_clone(p)
  return p * #CLONE_DELAYS
end

local function remove_clones(p)
  for j = 0, #CLONE_DELAYS - 1 do
    game.clone(first_clone(p) + j)
  end
end

local function set_clones(p)
  for j = 1, #CLONE_DELAYS do
    game.clone(first_clone(p) + j - 1, p, CLONE_DELAYS[j])
  end
end

-- Makes the purple garibs as many as the option asks. More: the next garibs of the pool that are still there. Fewer:
-- the last ones that nobody took get their own colors back, and go back to the pool.
local function fit_purple()
  local want = math.min(purple_garibs(), #pool // 4)
  while #purple < want and picked < #pool do
    picked = picked + 1
    local j = game.random(picked, #pool)
    pool[picked], pool[j] = pool[j], pool[picked]
    local k = pool[picked]
    local x, y, z, can = game.garib(k)
    if can then
      purple[#purple + 1] = k
      game.tint_garib(k, PURPLE_COLOR)
    end
  end
  local i = #purple
  while #purple > want and i >= 1 do
    local k = purple[i]
    if not taken[k] then
      game.tint_garib(k, OWN_COLOR)
      table.remove(purple, i)
      for at = 1, picked do
        if pool[at] == k then
          pool[at], pool[picked] = pool[picked], pool[at]
          picked = picked - 1
          break
        end
      end
    end
    i = i - 1
  end
end

local function choose_purple()
  local n = game.garib_count()
  pool = {}
  for k = 0, n - 1 do
    local x, y, z, can = game.garib(k)
    if can then
      pool[#pool + 1] = k
    end
  end
  purple = {}
  fit_purple()
  if #purple > 0 then
    game.lock_exit(true)
  else
    done = true
  end
end

-- How far player p's nearest clone is, in whole meters, or nothing while none shows.
local function nearest_clone(p)
  local x, y, z = game.pos(p)
  local best
  if not x or not back[p] then
    return nil
  end
  for j = 0, #CLONE_DELAYS - 1 do
    local cx, cy, cz = game.clone_pos(first_clone(p) + j)
    if cx then
      local dx, dy, dz = cx - x, cy - y, cz - z
      local d = dx * dx + dy * dy + dz * dz
      if not best or d < best then
        best = d
      end
    end
  end
  return best and math.floor(math.sqrt(best) / METER)
end

local function status(p)
  if done then
    game.show(p, "Purple garibs " .. takenCount .. "/" .. #purple, 60)
  else
    local left = math.max(max_lives() - deaths[p], 0)
    local d = nearest_clone(p)
    -- The nearest clone's distance goes on the row below the lives.
    game.show(p, "Purple garibs " .. takenCount .. "/" .. #purple .. "   Lives " .. left ..
              (d and ("\nClone " .. d .. " m") or ""), 40)
  end
end

function on_join(p)
  if not on then
    return
  end
  deaths[p] = 0
  back[p] = false
  restart[p] = false
  from[p] = nil
end

function on_leave(p)
  if not on then
    return
  end
  remove_clones(p)
  deaths[p] = nil
  from[p] = nil
end

function on_death(p)
  if not on or done or deaths[p] == nil then
    return
  end
  remove_clones(p)
  back[p] = false
  from[p] = nil
  deaths[p] = deaths[p] + 1
  if deaths[p] >= max_lives() then
    restart[p] = true
  end
end

local function finish()
  done = true
  game.lock_exit(false)
  for p = 0, 15 do
    if deaths[p] then
      remove_clones(p)
    end
  end
end

function on_frame()
  if not on then
    return
  end
  if not purple then
    if game.garib_count() == 0 then
      return
    end
    choose_purple()
  end
  if not done then
    fit_purple()
    for i = 1, #purple do
      local k = purple[i]
      if not taken[k] then
        local x, y, z, can = game.garib(k)
        if not can then
          taken[k] = true
          takenCount = takenCount + 1
        end
      end
    end
    if takenCount >= #purple then
      finish()
    end
  end
  for p = 0, 15 do
    if deaths[p] and game.has_player(p) then
      if not done then
        if not back[p] and not game.dying(p) then
          if restart[p] then
            -- No lives left: the level starts again for this player.
            if game.to_start(p) then
              restart[p] = false
              deaths[p] = 0
            end
          else
            local x, y, z = game.pos(p)
            if not from[p] then
              from[p] = {x, y, z}
            end
            local dx, dy, dz = x - from[p][1], y - from[p][2], z - from[p][3]
            if dx * dx + dy * dy + dz * dz > AWAY * AWAY then
              back[p] = true
              from[p] = nil
              set_clones(p)
            end
          end
        elseif back[p] and not game.dying(p) then
          local x, y, z = game.pos(p)
          for j = 0, #CLONE_DELAYS - 1 do
            local cx, cy, cz = game.clone_pos(first_clone(p) + j)
            if cx then
              local dx, dy, dz = cx - x, cy - y, cz - z
              if dx * dx + dy * dy + dz * dz < TOUCH * TOUCH then
                game.kill(p)
                break
              end
            end
          end
        end
      end
      local f = game.frame()
      if f % 20 == 0 or (f % 5 == 0 and not done and (nearest_clone(p) or NEAR) < NEAR) then
        status(p)
      end
    end
  end
end
