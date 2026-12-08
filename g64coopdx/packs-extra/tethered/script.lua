-- Tethered: the players are tied together in a chain, in the order of their numbers. A tie is at most the tie length
-- long (reach()). A glove pulled past it is drawn back toward the glove it is tied to. A glove that falls pulls the
-- others after it. A line shows each tie.
--
-- Each tie pulls both its gloves toward each other: PULL of speed for each unit past the tie length, at most PULL_MAX.
-- A tie longer than SLACK times the tie length pulls nothing until its gloves come back closer: after a death, a glove
-- comes back at its own checkpoint, which may be far away.
-- A glove that dies or comes back isn't pulled, and doesn't pull.
-- With one player in the level, nothing is tied. The screen says so.

-- The tie length: the option TIE LENGTH, 400 unless the host sets it.
local function reach()
  return game.option(0, "TIE LENGTH", 400, 200, 1000, 50)
end

local SLACK = 4
local PULL = 1.5
local PULL_MAX = 60
local COLOR = 0xFFE070       -- a tie that holds
local TAUT = 0xFF5030        -- a tie that pulls

local ties = 0               -- the lines drawn last frame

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

function on_frame()
  local list = players()
  if #list < 2 then
    for k = 0, ties - 1 do
      game.line(k)
    end
    ties = 0
    if #list == 1 and game.frame() % 20 == 0 then
      game.show(list[1], "Tethered: 1 player", 40)
    end
    return
  end
  local push = {}
  for i = 1, #list do
    push[list[i]] = {0, 0, 0}
  end
  for i = 1, #list - 1 do
    local a, b = list[i], list[i + 1]
    local taut = false
    if not game.dying(a) and not game.dying(b) then
      taut = pull(a, b, push)
    end
    game.line(i - 1, a, b, taut and TAUT or COLOR)
  end
  for k = #list - 1, ties - 1 do
    game.line(k)
  end
  ties = #list - 1
  for i = 1, #list do
    local p = list[i]
    local v = push[p]
    if v[1] ~= 0 or v[2] ~= 0 or v[3] ~= 0 then
      game.push(p, clamp(v[1]), clamp(v[2]), clamp(v[3]))
    end
  end
end
