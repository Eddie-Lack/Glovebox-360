-- Garib Race: take more garibs than the others before the time runs out. Touch another player to steal one of
-- theirs.
--
-- The race starts at the level's first frame and lasts the race time (race()). The level's exits stay shut while it
-- runs. A shorter race time can end a race that runs at once.
-- Each player's count starts at 0. A garib taken adds 1 to the count of the player who took it.
-- When two gloves touch, the faster one takes one garib from the other, if the other has one. The other is
-- pushed away. Both are then safe from steals for SAFE frames. The speed is how far a glove went in the last frame.
-- When every garib is taken, or nobody has taken one for IDLE frames, the clock goes down to LAST. In the last LAST
-- frames everyone but the leaders is faster by CHASE percent.
-- When the time runs out, the player with the most garibs wins. Players with the same count share the win. The
-- places show for END frames. Then the exits open, and everyone goes to the next level with a new race.
-- Alone, the race ends as soon as every garib is taken, and shows the time that it took.
-- The counts are the race's own. The game's garib counter counts as usual.
-- A level without garibs has no race.

local SAFE = 60             -- 3 seconds, at 20 frames a second
local TOUCH = 30
local IDLE = 600
local LAST = 600
local CHASE = 25
local END = 160
-- The levels, by number: the worlds' three, in the game's order.
local LEVELS = {10, 11, 12, 15, 16, 17, 20, 21, 22, 25, 26, 27, 30, 31, 32, 35, 36, 37}
-- The gloves' own colors, by player. Players 8 to 15 have those of 0 to 7.
local COLORS = {[0] = 0xFFFFFF, 0x60A0FF, 0x70FF70, 0xFFE040, 0xFF6060, 0xC070FF, 0xFFA040, 0x60FFFF}

-- Frames in a race: the option RACE TIME, 3 minutes unless the host sets it.
local function race()
  return game.option(0, "RACE TIME", 3, 1, 10, 1, "MIN") * 1200
end

local on = game.level_garibs() > 0
local started
local ending = 0            -- the frame at which the race ends
local cut                   -- an earlier end, once the garibs are gone
local list = {}             -- the players in the level
local count = {}            -- by player
local taken = 0             -- the garibs taken in the level
local takenAt               -- the frame of the last one
local safeUntil = {}        -- by player
local note = {}             -- by player: the last steal's change to their count, the other player and its end
local last = {}             -- by player: where the glove was last frame
local speed = {}            -- by player
local fast = {}             -- by player: has the last seconds' speed
local overAt                -- the frame at which the race ended
local places                -- the players by place, once the race is over

local function look_for_players()
  list = {}
  for p = 0, 15 do
    if game.has_player(p) then
      count[p] = count[p] or 0
      safeUntil[p] = safeUntil[p] or 0
      list[#list + 1] = p
    end
  end
end

-- The players by count, the most first. Equal counts go by number.
local function ranking()
  local r = {}
  for i = 1, #list do
    r[i] = list[i]
  end
  table.sort(r, function(a, b)
    if count[a] ~= count[b] then
      return count[a] > count[b]
    end
    return a < b
  end)
  return r
end

-- A player's place: 1 and up. Equal counts share one.
local function place_of(p)
  local n = 1
  for i = 1, #list do
    if count[list[i]] > count[p] then
      n = n + 1
    end
  end
  return n
end

local function clock(f)
  local s = (f + 19) // 20
  return s // 60 .. ":" .. string.format("%02d", s % 60)
end

function on_garib(p)
  if on and started and not overAt then
    count[p] = (count[p] or 0) + 1
    taken = taken + 1
    takenAt = game.frame()
  end
end

local function steal(thief, victim)
  local f = game.frame()
  count[victim] = count[victim] - 1
  count[thief] = count[thief] + 1
  safeUntil[victim], safeUntil[thief] = f + SAFE, f + SAFE
  note[thief] = {"+1", victim, f + 30}
  note[victim] = {"-1", thief, f + 30}
  local x, y, z = game.pos(victim)
  local tx, _, tz = game.pos(thief)
  local d = math.sqrt((x - tx) ^ 2 + (z - tz) ^ 2) + 0.01
  game.push(victim, (x - tx) / d * 10, 6, (z - tz) / d * 10)
  game.effect("sparkles", x, y + 20, z)
  game.sound(thief, "good")
  game.sound(victim, "bad")
end

local function steals()
  local f = game.frame()
  for i = 1, #list do
    local p = list[i]
    local x, y, z = game.pos(p)
    local l = last[p]
    speed[p] = l and math.sqrt((x - l[1]) ^ 2 + (y - l[2]) ^ 2 + (z - l[3]) ^ 2) or 0
    last[p] = {x, y, z}
  end
  for i = 1, #list do
    for j = i + 1, #list do
      local a, b = list[i], list[j]
      local ax, ay, az = last[a][1], last[a][2], last[a][3]
      local bx, by, bz = last[b][1], last[b][2], last[b][3]
      if (ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2 < TOUCH * TOUCH and speed[a] ~= speed[b]
          and not game.dying(a) and not game.dying(b) then
        if speed[b] > speed[a] then
          a, b = b, a
        end
        if count[b] > 0 and f >= safeUntil[b] then
          steal(a, b)
        end
      end
    end
  end
end

-- In the last seconds everyone but the leaders is faster.
local function chase(running)
  local best = 0
  for i = 1, #list do
    best = math.max(best, count[list[i]])
  end
  for i = 1, #list do
    local p = list[i]
    local want = running and #list > 1 and count[p] < best
    if want ~= (fast[p] or false) then
      fast[p] = want
      game.boost(p, want and CHASE or 0)
    end
  end
end

local function finish()
  overAt = game.frame()
  places = ranking()
  chase(false)
  game.sound(-1, "start")
end

-- A row at the top with each player's count, gray while they are safe, and a second one at the bottom with
-- more than 8 players.
local function row()
  for i = 1, #list do
    local low, n = i > 8, math.min(#list, 8)
    if low then
      n = #list - 8
    end
    local x, p = 160 + math.floor(((i - 1) % 8 - (n - 1) / 2) * 39), list[i]
    game.hud_text(-1, x, low and 228 or 13, "P" .. (p + 1) .. " " .. count[p],
                  game.frame() < safeUntil[p] and 0x909090 or COLORS[p % 8])
  end
end

-- After the race: every player with their place, in two columns with more than 8 players.
local function results()
  local n = #places
  local rows = n > 8 and (n + 1) // 2 or n
  game.hud_box(-1, 160, 60 + rows * 7, n > 8 and 260 or 170, rows * 14 + 8, 0x101828, 190)
  for i = 1, n do
    local p = places[i]
    if count[p] then
      local x = n > 8 and (i > rows and 225 or 95) or 160
      local who = n > 8 and "P" .. (p + 1) or "{" .. p .. "}"
      game.hud_text(-1, x, 62 + ((i - 1) % rows) * 14 + 7, place_of(p) .. "  " .. who .. "  " .. count[p],
                    COLORS[p % 8])
    end
  end
end

local function draw()
  local f = game.frame()
  game.hud_clear()
  if #list == 1 and not overAt and f - started < 60 then
    -- The others may still be on their way into the level.
    return
  end
  if #list == 1 then
    -- Alone: the time that the race has taken.
    local t = (overAt or f) - started
    game.hud_text(-1, 160, 56, clock(t), overAt and 0x60FF60 or 0xFFFFFF, 2)
    if overAt then
      game.hud_text(-1, 160, 74, count[list[1]] .. "/" .. game.level_garibs(), 0x60FF60, 2)
    end
    return
  end
  if overAt then
    results()
    return
  end
  row()
  local left = math.max(ending - f, 0)
  game.hud_text(-1, 160, 56, clock(left), left <= LAST and 0xFF5050 or 0xFFFFFF, 2)
  for i = 1, #list do
    local p = list[i]
    -- The own count and place, between the game's health and lives.
    game.hud_text(p, 160, 220, "" .. count[p], f < safeUntil[p] and 0x909090 or COLORS[p % 8], 3)
    game.hud_text(p, 192, 214, place_of(p) .. "/" .. #list, 0xFFFFFF)
    if note[p] and f < note[p][3] then
      local up = note[p][1] == "+1"
      game.hud_text(p, 160, 186, note[p][1] .. " {" .. note[p][2] .. "}", up and 0x60FF60 or 0xFF5050, 2)
    end
  end
end

-- ---- The players that the computer plays (the Debug menu's Bots): to the nearest garib, and after a player with
-- garibs who is closer, or when no garib is left.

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
  local b, f = bots[p] or {skip = {}}, game.frame()
  bots[p] = b
  local x, y, z = game.pos(p)
  if (f + p) % 10 == 0 or not b.goal then
    local best
    b.goal = -1
    for k = 0, game.garib_count() - 1 do
      local gx, gy, gz, free = game.garib(k)
      if free and f >= (b.skip[k] or 0) then
        local d = (gx - x) ^ 2 + (gz - z) ^ 2 + 4 * (gy - y) ^ 2
        if not best or d < best then
          best, b.goal = d, k
        end
      end
    end
    for i = 1, #list do
      local q = list[i]
      if q ~= p and count[q] > 0 and f >= safeUntil[q] and not game.dying(q) then
        local qx, qy, qz = game.pos(q)
        local d = (qx - x) ^ 2 + (qz - z) ^ 2 + 4 * (qy - y) ^ 2
        if not best or d < best then
          best, b.goal = d, 10000 + q
        end
      end
    end
    if b.goal ~= b.last then
      b.last, b.since = b.goal, f
    end
  end
  if b.goal >= 10000 then
    if game.has_player(b.goal - 10000) then
      go(p, game.pos(b.goal - 10000))
    end
  elseif b.goal >= 0 then
    -- A garib out of reach for 10 seconds waits.
    if f - b.since > 200 then
      b.skip[b.goal] = f + 400
    end
    local gx, gy, gz = game.garib(b.goal)
    go(p, gx, gy, gz)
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

function on_start()
  if on then
    game.tips(false)
    game.lock_exit(true)
  end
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
  if not started then
    started, takenAt = f, f
  end
  if not overAt then
    local all = taken >= game.level_garibs()
    if #list > 1 then
      if not cut and (all or f - takenAt >= IDLE) then
        cut = f + LAST
        if started + race() > cut then
          game.sound(-1, "checkpoint")
        end
      end
      steals()
    end
    ending = math.min(started + race(), cut or started + race())
    local left = ending - f
    if left <= LAST then
      chase(true)
    end
    if left <= 200 and left > 0 and left % 20 == 0 then
      game.sound(-1, "tick")
    end
    if left <= 0 or all and #list == 1 then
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

-- The next player in this place starts with no garibs and no extra speed.
function on_leave(p)
  last[p], bots[p], fast[p] = nil, nil, nil
  count[p], safeUntil[p], note[p] = nil, nil, nil
  game.boost(p)
end
