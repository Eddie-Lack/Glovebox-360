-- Swarm: waves of the level's own enemies come for the players. Each enemy that a player's glove or ball beats is a
-- point. A hit to a glove costs a point, not health. The first player to reach the goal wins.
--
-- It shows what a game mode can do with a script alone: its own enemies (game.spawn_enemy, game.move_enemy), its own
-- rules (the hook before_hurt and the event on_enemy_death), and its own HUD (game.hud_box and game.hud_text).
--
-- A wave is one enemy for each player. It comes in on ground near the player. While CROWD enemies for each player are
-- there, the next wave waits. Every enemy of a wave goes for the nearest glove. One that fell out of the level, or
-- that can't get near anyone, comes in again near a player.
-- When the last enemy of a wave is beaten, the next wave comes in BREAK frames.
-- A level holds 30 enemies, the beaten ones too. When it takes no more, its own enemies of the waves' kind come in.
-- Once they are all gone, the match ends when the last wave is beaten, or LAST frames after it came. Then the player
-- with the most points wins.
-- After a hit a glove is pushed away and is safe for SAFE frames.
-- At the end the places show for END frames. Then the exits open, and everyone goes to the next level with a new match.

-- The levels, by number: the worlds' three, in the game's order. Space 3 has no enemy that a glove beats.
local LEVELS = {10, 11, 12, 15, 16, 17, 20, 21, 22, 25, 26, 27, 30, 31, 32, 35, 36}
-- The gloves' own colors, by player. Players 8 to 15 have those of 0 to 7.
local COLORS = {[0] = 0xFFFFFF, 0x60A0FF, 0x70FF70, 0xFFE040, 0xFF6060, 0xC070FF, 0xFFA040, 0x60FFFF}
local FIRST = 200  -- the first wave's frame, 20 a second
local FAR = 250    -- how far from a glove a new enemy comes in, at most
local SAFE = 60
local CROWD = 3
local STEP = 3     -- how far a wave's enemy goes in a frame
local LOST = 100   -- frames without getting nearer, after which an enemy comes in again
local LAST = 900
local BREAK = 60
local END = 160

-- The points to win: the option GOAL, 10 unless the host sets it.
local function goal()
  return game.option(0, "GOAL", 10, 5, 30, 5)
end

-- The time between waves: the option WAVE TIME, 15 seconds unless the host sets it.
local function waveTime()
  return game.option(1, "WAVE TIME", 15, 5, 60, 5, "S") * 20
end

local on = false
for i = 1, #LEVELS do
  on = on or LEVELS[i] == game.level()
end
-- The kinds that a glove beats with a slam, the best first. Every level of LEVELS has one of them.
local BEATEN = {10, 15, 43, 12}
local kinds = {}     -- the kinds for the waves: those of BEATEN that the level has, then its others
local kind = nil     -- the kind that game.spawn_enemy took
local list = {}      -- the players in the level
local points = {}    -- by player
local safeUntil = {} -- by player: the frame until which a hit costs nothing
local hit = {}       -- by player: hit in the last frame
local note = {}      -- by player: the last change of their points and its end
local foes = {}      -- by enemy: the waves' enemies that are alive, each with its home, which game.move_enemy moves
local coming = {}    -- the players whose enemy of the wave is still to come
local nextWave = FIRST
local wave = 0
local fullAt         -- the frame at which the level took no more enemies
local overAt         -- the frame at which the match ended
local places         -- the players by place, once the match is over

local function look_for_players()
  list = {}
  for p = 0, 15 do
    if game.has_player(p) then
      points[p] = points[p] or 0
      list[#list + 1] = p
    end
  end
end

-- A player's place: 1 and up. Equal points share one.
local function place_of(p)
  local n = 1
  for i = 1, #list do
    if points[list[i]] > points[p] then
      n = n + 1
    end
  end
  return n
end

-- A place on the ground near player p, about as high as the glove and in sight of it, or nothing. It looks far from
-- the glove first, then closer.
local function near(p)
  local x, y, z = game.pos(p)
  for i = 1, 5 do
    local a, r = game.random() * 6.2831853, FAR * (1.1 - 0.15 * i)
    local ex, ez = x + r * math.cos(a), z + r * math.sin(a)
    local g = game.ground(ex, y + 60, ez)
    if g and g > y - 60 and game.sees(x, y + 20, z, ex, g + 20, ez) then
      return ex, g + 15, ez
    end
  end
end

-- One enemy of the wave for player p. The first kind that the level can take is the waves' kind from then on. Gives
-- true when p's enemy needs no other try.
local function send(p)
  if not game.has_player(p) then
    return true
  end
  if game.dying(p) then
    return false
  end
  local x, y, z = near(p)
  if not x then
    return false
  end
  local k
  for i = 1, #kinds do
    k = (kind == nil or kinds[i] == kind) and game.spawn_enemy(kinds[i], x, y, z)
    if k then
      kind = kinds[i]
      break
    end
  end
  if k then
    foes[k] = {x = x, y = y, z = z, best = 1e9, bestAt = game.frame()}
    game.effect("flash", x, y + 20, z)
    return true
  end
  -- The level takes no more. Its own enemies of that kind come, wherever they are (chase()).
  for i = 0, game.enemy_count() - 1 do
    local ex, ey, ez, enemyKind, live = game.enemy(i)
    if live and enemyKind == kind and not foes[i] and game.move_enemy(i, ex, ey, ez) then
      foes[i] = {x = ex, y = ey, z = ez, best = 0, bestAt = -LOST}
      return true
    end
  end
  fullAt = fullAt or game.frame()
  return true
end

local function move(k, e, x, y, z)
  e.x, e.y, e.z = e.x + x, e.y + y, e.z + z
  game.move_enemy(k, e.x, e.y, e.z)
end

-- Every enemy of the waves goes for the nearest glove, around holes and walls.
local function chase()
  local f, alive = game.frame(), 0
  for k = 0, game.enemy_count() - 1 do
    local e = foes[k]
    local x, y, z, _, live = game.enemy(k)
    if e and not live then
      foes[k] = nil
    elseif e then
      alive = alive + 1
      local best, bx, by, bz, who
      for i = 1, #list do
        local p = list[i]
        if not game.dying(p) then
          local px, py, pz = game.pos(p)
          local d = (px - x) ^ 2 + (pz - z) ^ 2 + 4 * (py - y) ^ 2
          if not best or d < best then
            best, bx, by, bz, who = d, px, py, pz, p
          end
        end
      end
      if best then
        best = math.sqrt(best)
        if best < e.best - 10 or best < 60 then
          e.best, e.bestAt = best, f
        end
        if math.abs(y - by) > 200 or f - e.bestAt > LOST then
          local nx, ny, nz = near(who)
          if nx then
            move(k, e, nx - x, ny - y, nz - z)
            game.effect("flash", nx, ny + 20, nz)
          end
          e.best, e.bestAt = 1e9, f
        elseif best > 20 then
          local dx, dz = bx - x, bz - z
          local d = math.sqrt(dx * dx + dz * dz) + 0.01
          dx, dz = dx / d, dz / d
          local under = game.ground(x, y + 40, z) or y
          -- Straight on, or up to a right angle to a side: always the same side first for one enemy.
          local side = k % 2 == 0 and 1 or -1
          for i = 0, 2 do
            local s = (i == 0 and 0 or i == 1 and 1 or -1) * side
            local ux, uz = i == 0 and dx or -dz * s, i == 0 and dz or dx * s
            local g = game.ground(x + ux * 25, y + 45, z + uz * 25)
            if g and g > under - 60 then
              g = game.ground(x + ux * STEP, y + 45, z + uz * STEP) or under
              move(k, e, ux * STEP, math.max(g - under, 0), uz * STEP)
              break
            end
          end
        end
      end
    end
  end
  return alive
end

local function finish()
  overAt = game.frame()
  places = {}
  for i = 1, #list do
    places[i] = list[i]
  end
  table.sort(places, function(a, b)
    if points[a] ~= points[b] then
      return points[a] > points[b]
    end
    return a < b
  end)
  game.sound(-1, "start")
end

function on_start()
  if not on then
    return
  end
  local has = {}
  for k = 0, game.enemy_count() - 1 do
    local _, _, _, enemyKind = game.enemy(k)
    if enemyKind and not has[enemyKind] then
      has[enemyKind] = true
      kinds[#kinds + 1] = enemyKind
    end
  end
  for i = #BEATEN, 1, -1 do
    if has[BEATEN[i]] then
      table.insert(kinds, 1, BEATEN[i])
    end
  end
  game.tips(false)
  game.lock_exit(true)
end

function on_enemy_death(k, p)
  if not on or overAt or p == nil or not game.has_player(p) then
    return
  end
  points[p] = (points[p] or 0) + 1
  note[p] = {"+1", game.frame() + 30}
  game.sound(p, "good")
end

-- A hit costs a point, not health. Inside a hook, only the script's own values and a few calls may be used.
function before_hurt(p)
  if not on then
    return nil
  end
  if not overAt and game.frame() >= (safeUntil[p] or 0) then
    safeUntil[p] = game.frame() + SAFE
    hit[p] = true
  end
  return false
end

-- A hit glove loses a point and is pushed away from the nearest enemy.
local function take_hit(p)
  hit[p] = nil
  if points[p] > 0 then
    points[p] = points[p] - 1
    note[p] = {"-1", game.frame() + 30}
  end
  local x, y, z = game.pos(p)
  local best, dx, dz
  for k = 0, game.enemy_count() - 1 do
    local ex, _, ez, _, live = game.enemy(k)
    if live then
      local d = (x - ex) ^ 2 + (z - ez) ^ 2
      if not best or d < best then
        best, dx, dz = d, x - ex, z - ez
      end
    end
  end
  if best then
    local d = math.sqrt(best) + 0.01
    game.push(p, dx / d * 14, 8, dz / d * 14)
  end
  game.effect("stars", x, y + 20, z)
  game.sound(p, "bad")
end

-- A row at the top with each player's points, and a second one at the bottom with more than 8 players.
local function row()
  for i = 1, #list do
    local low, n = i > 8, math.min(#list, 8)
    if low then
      n = #list - 8
    end
    local x, p = 160 + math.floor(((i - 1) % 8 - (n - 1) / 2) * 39), list[i]
    game.hud_text(-1, x, low and 233 or 13, "P" .. (p + 1) .. " " .. points[p], COLORS[p % 8])
  end
end

-- After the match: every player with their place, in two columns with more than 8 players.
local function results()
  local n = #places
  local rows = n > 8 and (n + 1) // 2 or n
  game.hud_box(-1, 160, 60 + rows * 7, n > 8 and 260 or 170, rows * 14 + 8, 0x101828, 190)
  for i = 1, n do
    local p = places[i]
    if points[p] then
      local x = n > 8 and (i > rows and 225 or 95) or 160
      local who = n > 8 and "P" .. (p + 1) or "{" .. p .. "}"
      game.hud_text(-1, x, 62 + ((i - 1) % rows) * 14 + 7, place_of(p) .. "  " .. who .. "  " .. points[p],
                    COLORS[p % 8])
    end
  end
end

-- The box at the bottom middle, between the game's health and lives, has this player's points, and the next wave
-- under them.
local function draw()
  local f = game.frame()
  game.hud_clear()
  game.hud_box(-1, 160, 206, 126, 28, 0x101828, 180)
  for i = 1, #list do
    local p = list[i]
    local safe = f < (safeUntil[p] or 0)
    game.hud_text(p, 160, 204, "POINTS " .. points[p] .. "/" .. goal(), safe and 0x909090 or 0xFFD040)
    if note[p] and f < note[p][2] then
      game.hud_text(p, 160, 180, note[p][1], note[p][1] == "+1" and 0x60FF60 or 0xFF5050, 3)
    end
  end
  if fullAt or overAt then
    game.hud_text(-1, 160, 216, "LAST WAVE", 0xFF8060)
  else
    local left = math.max(nextWave - f, 0)
    game.hud_text(-1, 160, 216, "WAVE " .. (wave + 1) .. " IN " .. (left + 19) // 20, 0xFFFFFF)
  end
  if overAt then
    results()
  elseif #list > 1 then
    row()
  end
end

-- ---- The players that the computer plays (the Debug menu's Bots): to the nearest enemy of the waves, and a jump with
-- a slam onto it.

local bots, DIRS = {}, {}
for i = 0, 11 do
  DIRS[i + 1] = {math.cos(i * 0.5235988), math.sin(i * 0.5235988)}
end

-- Steers bot p toward a place: around holes, up steps, and with a jump when it doesn't get on.
local function go(p, tx, ty, tz)
  local b, f = bots[p], game.frame()
  local x, y, z = game.pos(p)
  if f % 20 == p then
    if b.x and (x - b.x) ^ 2 + (z - b.z) ^ 2 < 625 then
      b.jump, b.turn, b.side = f + 14, f + 25, -(b.side or 1)
    end
    b.x, b.z = x, z
  end
  local dx, dz = tx - x, tz - z
  local d = math.sqrt(dx * dx + dz * dz) + 0.01
  if d > 50 and ((f + p) % 4 == 0 or not b.dir) then
    local best
    for i = 1, 12 do
      local ux, uz = DIRS[i][1], DIRS[i][2]
      local score, h = 60 * (ux * dx + uz * dz) / d, y
      if f < (b.turn or 0) then
        score = score + 40 * (uz * dx - ux * dz) / d * b.side
      end
      for k = 1, 3 do
        local g = game.ground(x + ux * 45 * k, h + 45, z + uz * 45 * k)
        if not g then
          score = score - 60
          break
        end
        score = score - (g < h - 90 and 50 or g > h + 40 and 25 or 0)
        h = g
      end
      if not best or score > best then
        best, b.dir = score, DIRS[i]
      end
    end
  end
  local left = (b.jump or 0) - f
  local jump = left >= 8 or left > 0 and left < 6 or d < 70 and ty > y + 25 and f % 24 < 5
  if d < 50 then
    game.walk(p, tx, tz, jump and 0x8000 or 0)
  else
    game.walk(p, x + b.dir[1] * 200, z + b.dir[2] * 200, jump and 0x8000 or 0)
  end
end

local function run_bot(p)
  local b, f = bots[p] or {}, game.frame()
  bots[p] = b
  local x, y, z = game.pos(p)
  local best, bx, by, bz
  for k = 0, game.enemy_count() - 1 do
    if foes[k] then
      local ex, ey, ez = game.enemy(k)
      local d = (ex - x) ^ 2 + (ez - z) ^ 2 + 9 * (ey - y) ^ 2
      if not best or d < best then
        best, bx, by, bz = d, ex, ey, ez
      end
    end
  end
  local t = f - (b.slam or -100)
  if not best then
    game.press(p)
  elseif t < 30 then
    game.walk(p, bx, bz, t < 12 and 0x8000 or t >= 17 and t < 21 and 0x2000 or 0)
  else
    go(p, bx, by, bz)
    if best < 80 * 80 then
      b.slam = f
    end
  end
end

local function next_level()
  for i = 1, #LEVELS do
    if LEVELS[i] == game.level() then
      return LEVELS[i % #LEVELS + 1]
    end
  end
  return LEVELS[1]
end

function on_frame()
  if not on then
    return
  end
  look_for_players()
  local f = game.frame()
  if #list == 0 then
    return
  end
  if not overAt then
    local alive = chase()
    if alive == 0 and wave > 0 then
      nextWave = math.min(nextWave, f + BREAK)
    end
    if f >= nextWave and not fullAt and alive < CROWD * #list then
      wave = wave + 1
      nextWave = f + waveTime()
      for i = 1, #list do
        coming[list[i]] = true
      end
      game.sound(-1, "checkpoint")
    end
    local waiting = false
    for p = 0, 15 do
      if coming[p] then
        coming[p] = not fullAt and not send(p) or nil
        waiting = waiting or coming[p]
      end
    end
    local won = fullAt and not waiting and (alive == 0 and f - fullAt > 5 or f - fullAt >= LAST)
    for i = 1, #list do
      local p = list[i]
      if hit[p] then
        take_hit(p)
      end
      won = won or points[p] >= goal()
    end
    if won then
      finish()
    end
  elseif f - overAt >= END then
    game.lock_exit(false)
    game.to_level(next_level())
  end
  if f % 5 == 0 or f == overAt then
    draw()
  end
  for i = 1, #list do
    local p = list[i]
    if f > 40 and game.bot(p) and not game.dying(p) then
      run_bot(p)
    end
  end
end

-- The next player in this place starts with no points.
function on_leave(p)
  bots[p], coming[p], hit[p] = nil, nil, nil
  points[p], safeUntil[p], note[p] = nil, nil, nil
end
