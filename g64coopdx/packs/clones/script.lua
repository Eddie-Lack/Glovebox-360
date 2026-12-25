-- Clones: dark copies of your glove follow your path, one after another. A clone that touches you kills you.
-- Take every purple garib: the clones go away, and the level's exit opens.
--
-- Each player has their own clones. They follow that player's path and touch only that player.
-- Your clones start once you have moved AWAY from where you came into play (the level's start or a checkpoint), and
-- follow CLONE_DELAYS frames behind you. With half of the purple garibs taken, one more follows, LAST_DELAY behind you.
-- After a death your clones go on along your path until you are back, and touch nobody. They start again, one after
-- another, once you have moved away again.
-- The screen shows the purple garibs taken, and below them how far your nearest clone is, in meters of 20 units. A
-- clone nearer than ALARM meters ticks.
-- Each player has the lives (max_lives()) in a level: the game's own counter of lives shows them. Every death takes
-- one. With none left, you start the level again with all your lives: back to its first checkpoint. The purple garibs
-- that anyone took stay taken. Once all are taken, you have the lives back that you came with.
-- The purple garibs are the same for every player: some of the level's own garibs (purple_garibs()), chosen with the
-- script's random numbers, which the session's seed moves on. They are the same on every machine, and others in
-- another game. Anyone can take them. When all are taken, every clone goes away. When the host changes their number,
-- garibs that nobody took become purple or lose their color.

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
local LAST_DELAY = 45                 -- the same for the clone that comes with half of the purple garibs taken
local EACH = #CLONE_DELAYS + 1        -- the clones that one player can have
local TOUCH = 22                      -- how near a clone kills
local AWAY = 60                       -- how far a glove moves from where it came into play before its clones start
local PURPLE_COLOR = 0xB040FF
local OWN_COLOR = 0xFFFFFF            -- a garib's own colors
local METER = 20                      -- game units in a meter on the screen
local NEAR = 10                       -- meters: nearer than this, the nearest clone's distance shows four times a second
local ALARM = 4                       -- meters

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
local dead = {}         -- true from a player's death until their glove is back
local own = {}          -- the lives a player came with
local restart = {}      -- true when a player has no lives left and starts the level again once back
local from = {}         -- where a player's glove came into play, until it has moved AWAY

local function first_clone(p)
  return p * EACH
end

local function remove_clones(p)
  for j = 0, EACH - 1 do
    game.clone(first_clone(p) + j)
  end
end

local function set_clones(p)
  for j = 1, #CLONE_DELAYS do
    game.clone(first_clone(p) + j - 1, p, CLONE_DELAYS[j])
  end
  if #purple > 1 and takenCount * 2 >= #purple then
    game.clone(first_clone(p) + EACH - 1, p, LAST_DELAY)
  end
end

-- The game's own counter shows n lives for player p.
local function show_lives(p, n)
  local has = game.lives(p) or n
  while has > n and game.take_life(p) do
    has = has - 1
  end
  while has < n do
    game.add_life(p)
    has = has + 1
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
  -- The script's random numbers start the same in every game: the seed says from where on they count.
  for i = 1, game.seed() % 1009 do
    game.random()
  end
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
  for j = 0, EACH - 1 do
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
  local line = "Purple garibs " .. takenCount .. "/" .. #purple
  if done then
    game.show(p, line, 60)
  else
    show_lives(p, math.max(max_lives() - deaths[p], 0))
    -- The nearest clone's distance goes on the row below.
    local d = nearest_clone(p)
    game.show(p, line .. (d and "\nClone " .. d .. " m" or ""), 40)
  end
end

function on_join(p)
  if not on then
    return
  end
  deaths[p] = 0
  back[p] = false
  restart[p] = false
  dead[p] = false
  from[p] = nil
  own[p] = game.lives(p)
  if not done then
    show_lives(p, max_lives())
  end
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
  dead[p] = true
  back[p] = false
  from[p] = nil
  deaths[p] = deaths[p] + 1
  if deaths[p] >= max_lives() then
    restart[p] = true
    game.sound(p, "bad")
  end
  show_lives(p, math.max(max_lives() - deaths[p], 0))
end

local function finish()
  done = true
  game.lock_exit(false)
  game.sound(-1, "good")
  for p = 0, 15 do
    if deaths[p] then
      for j = 0, EACH - 1 do
        local x, y, z = game.clone_pos(first_clone(p) + j)
        if x then
          game.effect("sparkles", x, y, z)
        end
      end
      remove_clones(p)
      show_lives(p, own[p] or max_lives())
    end
  end
end

-- The computer's players (the Debug menu's Bots). In Atlantis 1 they walk to the nearest purple garib, by the places of
-- the level's way (ROUTE: x, y and z, from the start to the exit) where it is far, and jump where they come no nearer.
-- They end at the exit. In the other levels they wander by themselves.
local ROUTE = {
  {-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}, {-40, 130, -1547}, {190, 153, -1775},
  {60, 153, -2016}, {-60, 153, -2256}, {80, 205, -2534}, {80, 211, -2691},
}
local bot = {}      -- by player: the place it walks to, how near it came, and the frames since

local function bot_goal(b, x, z)
  local gx, gy, gz, best
  for i = 1, #purple do
    local k = purple[i]
    local kx, ky, kz, can = game.garib(k)
    if can and not b.tried[k] then
      local d = (kx - x) ^ 2 + (kz - z) ^ 2
      if not best or d < best then
        gx, gy, gz, best, b.garib = kx, ky, kz, d, k
      end
    end
  end
  if not best then
    b.garib = nil
    gx, gy, gz = ROUTE[#ROUTE][1], ROUTE[#ROUTE][2], ROUTE[#ROUTE][3]
  end
  if gz < z - 260 then
    for i = 1, #ROUTE do
      if ROUTE[i][3] < z - 40 then
        return ROUTE[i][1], ROUTE[i][2], ROUTE[i][3]
      end
    end
  elseif gz > z + 260 then
    for i = #ROUTE, 1, -1 do
      if ROUTE[i][3] > z + 40 then
        return ROUTE[i][1], ROUTE[i][2], ROUTE[i][3]
      end
    end
  end
  return gx, gy, gz
end

local function run_bots()
  for p = 0, 15 do
    if purple and game.level() == 10 and game.has_player(p) and game.bot(p) then
      local x, y, z = game.pos(p)
      local b = bot[p] or {near = 1e9, stuck = 0, tried = {}}
      bot[p] = b
      if not y or game.dying(p) then
        b.x = nil
        game.press(p)
      else
        local gx, gy, gz = bot_goal(b, x, z)
        if gx ~= b.x or gz ~= b.z then
          b.x, b.z, b.near, b.stuck = gx, gz, 1e9, 0
        end
        local d = ((gx - x) ^ 2 + (gz - z) ^ 2) ^ 0.5
        if d < b.near - 6 then
          b.near, b.stuck = d, 0
        else
          b.stuck = b.stuck + 1
        end
        -- A garib that it can't reach is left out.
        if b.stuck > 160 and b.garib then
          b.tried[b.garib], b.stuck = true, 0
        end
        local c = game.frame() % 40
        local jump = b.stuck > 8 or gy > y + 25 and d < 200
        if done and d < 40 then
          game.press(p)
        else
          game.walk(p, gx, gz, jump and (c < 8 or c >= 12 and c < 18) and 0x8000 or 0)
        end
      end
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
    game.tips(false)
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
          if #purple > 1 and (takenCount - 1) * 2 < #purple and takenCount * 2 >= #purple then
            for p = 0, 15 do
              if back[p] then
                game.clone(first_clone(p) + EACH - 1, p, LAST_DELAY)
              end
            end
          end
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
        if dead[p] and not game.dying(p) then
          dead[p] = false
          remove_clones(p)
        end
        if not back[p] and not game.dying(p) then
          if restart[p] then
            -- No lives left: the level starts again for this player.
            if game.to_start(p) then
              restart[p] = false
              deaths[p] = 0
              show_lives(p, max_lives())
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
          for j = 0, EACH - 1 do
            local cx, cy, cz = game.clone_pos(first_clone(p) + j)
            if cx then
              local dx, dy, dz = cx - x, cy - y, cz - z
              if dx * dx + dy * dy + dz * dz < TOUCH * TOUCH then
                if game.kill(p) then
                  game.effect("flash", cx, cy + 20, cz)
                  game.sound(p, "boom")
                end
                break
              end
            end
          end
        end
      end
      local f = game.frame()
      local near = not done and f % 5 == 0 and nearest_clone(p) or NEAR
      if f % 20 == 0 or near < NEAR then
        status(p)
      end
      if near < ALARM then
        game.sound(p, "tick")
      end
    end
  end
  run_bots()
end
