-- Tethered: the players are tied together in a chain, in the order of their numbers. A tie is at most the tie length
-- long (reach()). A glove pulled past it is drawn back toward the glove it is tied to. A glove that falls pulls the
-- others after it. A line shows each tie.
--
-- Each tie pulls both its gloves toward each other: PULL of speed for each unit past the tie length, at most PULL_MAX.
-- A tie longer than SLACK times the tie length pulls nothing until its gloves come back closer: after a death, a glove
-- comes back at its own checkpoint, which may be far away.
-- A glove that dies or comes back isn't pulled, doesn't pull, and has no line.
-- A glove that has hung over nothing for HANG frames is hauled up to a glove it is tied to that stands higher. If it
-- still hangs after HAUL more frames, the tie lets go: the glove dies and comes back at its checkpoint.
-- With one player in the level, nothing is tied. The screen says so after ALONE frames.

-- The tie length: the option TIE LENGTH, 250 unless the host sets it.
local function reach()
  return game.option(0, "TIE LENGTH", 250, 200, 1000, 50)
end

local SLACK = 4
local PULL = 1.5
local PULL_MAX = 60
local COLOR = 0xFFE070       -- a tie that holds
local TAUT = 0xFF5030        -- a tie that pulls

local HANG = 15
local HAUL = 80
local HAUL_SPEED = 14        -- units a frame
local ALONE = 60

local ties = 0               -- the lines drawn last frame
local alone = 0              -- how long one player has been alone, in frames
local hanging = {}           -- how long each glove has been over nothing, in frames
local hauled = {}            -- the player who hauls up each glove that is hauled
local was = {}               -- where each glove was a frame ago

game.tips(false)

local function players()
  local list = {}
  for p = 0, 15 do
    if game.has_player(p) then
      list[#list + 1] = p
    end
  end
  return list
end

local function pull(a, b, push)
  local ax, ay, az = game.pos(a)
  local bx, by, bz = game.pos(b)
  local dx, dy, dz = bx - ax, by - ay, bz - az
  local d = math.sqrt(dx * dx + dy * dy + dz * dz)
  local r = reach()
  if d <= r or d > SLACK * r then
    return false
  end
  local s = (d - r) * PULL
  if s > PULL_MAX then
    s = PULL_MAX
  end
  s = s / d
  push[a][1], push[a][2], push[a][3] = push[a][1] + dx * s, push[a][2] + dy * s, push[a][3] + dz * s
  push[b][1], push[b][2], push[b][3] = push[b][1] - dx * s, push[b][2] - dy * s, push[b][3] - dz * s
  return true
end

local function clamp(v)
  if v > 200 then return 200 end
  if v < -200 then return -200 end
  return v
end

-- True while player p's glove is in the air with no ground under it.
local function over_nothing(p)
  return not game.dying(p) and not game.on_ground(p) and not game.ground(game.pos(p))
end

-- The glove that hauls up player list[i]: a neighbor in the chain that stands higher, or that already hauls.
local function anchor(list, i)
  local p = list[i]
  local _, y = game.pos(p)
  for k = i - 1, i + 1, 2 do
    local q = list[k]
    if q and not game.dying(q) and game.on_ground(q) then
      local _, qy = game.pos(q)
      if qy > y + 40 or hauled[p] == q then
        return q
      end
    end
  end
end

-- True while glove p, which glove q hauls, is farther from it across the ground than half the tie length.
local function to_go(p, q)
  if game.dying(p) or not game.has_player(q) then
    return false
  end
  local x, _, z = game.pos(p)
  local qx, _, qz = game.pos(q)
  return (x - qx) ^ 2 + (z - qz) ^ 2 > (reach() / 2) ^ 2
end

-- The push that hauls glove p up to glove q: straight up first, then across.
local function haul(p, q, push)
  local x, y, z = game.pos(p)
  local qx, qy, qz = game.pos(q)
  local last = was[p] or {x, y, z}
  local vx, vy, vz = 0, HAUL_SPEED, 0
  if y > qy + 40 then
    local dx, dz = qx - x, qz - z
    local d = math.sqrt(dx * dx + dz * dz) + 0.01
    vx, vy, vz = dx / d * HAUL_SPEED, 0, dz / d * HAUL_SPEED
  end
  push[p] = {vx - (x - last[1]), vy - (y - last[2]), vz - (z - last[3])}
end

function on_frame()
  local list = players()
  if #list < 2 then
    for k = 0, ties - 1 do
      game.line(k)
    end
    ties = 0
    alone = #list == 1 and alone + 1 or 0
    if alone >= ALONE and alone % 20 == 0 then
      game.show(list[1], "Tethered: 1 player", 40)
    end
    return
  end
  alone = 0
  local push = {}
  for i = 1, #list do
    local p = list[i]
    push[p] = {0, 0, 0}
    local hangs = over_nothing(p)
    hanging[p] = (hangs or hauled[p] and to_go(p, hauled[p])) and (hanging[p] or 0) + 1 or 0
    if hanging[p] > HANG + HAUL then
      if hangs then
        game.kill(p)
      end
      hanging[p] = 0
    end
    hauled[p] = hanging[p] > HANG and anchor(list, i) or nil
  end
  for i = 1, #list - 1 do
    local a, b = list[i], list[i + 1]
    if game.dying(a) or game.dying(b) then
      game.line(i - 1)
    else
      -- A glove that is hauled up doesn't pull its neighbors down.
      local taut = hauled[a] or hauled[b] or pull(a, b, push)
      game.line(i - 1, a, b, taut and TAUT or COLOR)
    end
  end
  for k = #list - 1, ties - 1 do
    game.line(k)
  end
  ties = #list - 1
  for i = 1, #list do
    local p = list[i]
    if hauled[p] then
      haul(p, hauled[p], push)
    end
    local x, y, z = game.pos(p)
    was[p] = {x, y, z}
    local v = push[p]
    if v[1] ~= 0 or v[2] ~= 0 or v[3] ~= 0 then
      game.push(p, clamp(v[1]), clamp(v[2]), clamp(v[3]))
    end
  end
end

function on_leave(p)
  hanging[p], hauled[p], was[p] = nil, nil, nil
end

-- ---- The players that the computer plays (the Debug menu's Bots): each to the nearest garib that no other one wants.

local bots, wanted, DIRS = {}, {}, {}
for i = 0, 11 do
  DIRS[i + 1] = {math.cos(i * 0.5235988), math.sin(i * 0.5235988)}
end
local WAY = {{-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}}

local function bot_goal(p, b, x, y, z)
  local f, near = game.frame(), nil
  if b.goal and f - b.from > 200 then
    b.skip[b.goal] = f + 600
  end
  local last = b.goal
  b.goal, wanted[p] = nil, nil
  for k = 0, game.garib_count() - 1 do
    local gx, gy, gz, free = game.garib(k)
    if free and f >= (b.skip[k] or 0) then
      local d = (gx - x) ^ 2 + (gz - z) ^ 2 + 4 * (gy - y) ^ 2
      for q = 0, 15 do
        if wanted[q] == k then
          d = d * 9
        end
      end
      if not near or d < near then
        near, b.goal, b.x, b.y, b.z = d, k, gx, gy, gz
      end
    end
  end
  wanted[p] = b.goal
  if b.goal ~= last then
    b.from = f
  end
  -- Atlantis 1 turns a corner after its start: the bot goes by these places to a garib farther on.
  if b.goal and game.level() == 10 and (b.x - x) ^ 2 + (b.z - z) ^ 2 > 62500 then
    for i = 1, #WAY do
      if z > WAY[i][3] + 60 and WAY[i][3] > b.z then
        b.x, b.y, b.z = WAY[i][1], WAY[i][2], WAY[i][3]
        break
      end
    end
  end
end

local function run_bot(p)
  local f = game.frame()
  local b = bots[p] or {skip = {}, from = f, side = 1}
  bots[p] = b
  local x, y, z = game.pos(p)
  if (f + p) % 10 == 0 or not b.x then
    bot_goal(p, b, x, y, z)
  end
  if not b.x then
    return
  end
  if f % 20 == p then
    if b.wasX and (x - b.wasX) ^ 2 + (z - b.wasZ) ^ 2 < 625 then
      b.jump, b.turn, b.side = f + 14, f + 25, -b.side
    end
    b.wasX, b.wasZ = x, z
  end
  local dx, dz = b.x - x, b.z - z
  local d = math.sqrt(dx * dx + dz * dz) + 0.01
  if (f + p) % 4 == 0 or not b.dir then
    local top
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
      if not top or score > top then
        top, b.dir = score, DIRS[i]
      end
    end
  end
  local left = (b.jump or 0) - f
  local jump = left >= 8 or left > 0 and left < 6 or d < 70 and b.y > y + 25 and f % 24 < 5
  local tx, tz = b.dir[1], b.dir[2]
  if d < 50 then
    tx, tz = dx / d, dz / d
  end
  game.walk(p, x + tx * 200, z + tz * 200, jump and 0x8000 or 0)
end

do
  local rules = on_frame
  function on_frame()
    rules()
    for p = 0, 15 do
      if game.has_player(p) and game.bot(p) and not game.dying(p) then
        run_bot(p)
      end
    end
  end
end
