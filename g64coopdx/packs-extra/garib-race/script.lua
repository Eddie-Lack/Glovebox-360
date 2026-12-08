-- Garib Race: take more garibs than the others before the time runs out. Touch another player to steal one of
-- theirs.
--
-- The race starts at the level's first frame and lasts the race time (race()). The level's exits stay shut while it
-- runs. A shorter race time can end a race that runs at once.
-- Each player's count starts at 0. A garib taken adds 1 to the count of the player who took it.
-- When two gloves touch, the faster one takes one garib from the other, if the other has one. The slower one is then
-- safe from steals for SAFE frames. The speed is how far a glove went in the last frame.
-- When the time runs out, the player with the most garibs wins. Players with the same count share the win.
-- The counts are the race's own. The game's garib counter counts as usual.
-- A level without garibs has no race.

local SAFE = 60             -- 3 seconds, at 20 frames a second
local TOUCH = 30
local SHOWN = 6             -- players on the text line at most

-- Frames in a race: the option RACE TIME, 3 minutes unless the host sets it.
local function race()
  return game.option(0, "RACE TIME", 3, 1, 10, 1, "MIN") * 1200
end

local on = game.level_garibs() > 0
local started
local count = {}            -- by player
local safeUntil = {}        -- by player
local noteUntil = {}        -- by player: a steal's text shows until then
local last = {}             -- by player: where the glove was last frame
local speed = {}            -- by player
local over = false
local result

local function name(p)
  return "P" .. (p + 1)
end

local function players()
  local list = {}
  for p = 0, 15 do
    if game.has_player(p) then
      if not count[p] then
        count[p] = 0
        safeUntil[p] = 0
        noteUntil[p] = 0
      end
      list[#list + 1] = p
    end
  end
  return list
end

-- The players by count, the most first. Equal counts go by number.
local function ranking(list)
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

local function clock(f)
  local s = (f + 19) // 20
  local m = s // 60
  s = s % 60
  return m .. ":" .. (s < 10 and "0" or "") .. s
end

local function board(list)
  local r = ranking(list)
  local text = ""
  for i = 1, math.min(#r, SHOWN) do
    text = text .. "  " .. name(r[i]) .. " " .. count[r[i]]
  end
  return text
end

local function finish(list)
  over = true
  game.lock_exit(false)
  local r = ranking(list)
  local best = r[1] and count[r[1]] or 0
  local names = ""
  for i = 1, #r do
    if count[r[i]] == best then
      names = names .. (names == "" and "" or " ") .. name(r[i])
    end
  end
  result = "Winner " .. names .. "  " .. best
end

function on_garib(p)
  if on and not over and started then
    count[p] = (count[p] or 0) + 1
  end
end

function on_frame()
  if not on then
    return
  end
  local list = players()
  if not started then
    started = game.frame()
    game.lock_exit(true)
  end
  for i = 1, #list do
    local p = list[i]
    local x, y, z = game.pos(p)
    if last[p] then
      local dx, dy, dz = x - last[p][1], y - last[p][2], z - last[p][3]
      speed[p] = math.sqrt(dx * dx + dy * dy + dz * dz)
    else
      speed[p] = 0
    end
    last[p] = {x, y, z}
  end
  local left = math.max(race() - (game.frame() - started), 0)
  if not over then
    for i = 1, #list do
      for j = i + 1, #list do
        local a, b = list[i], list[j]
        if not game.dying(a) and not game.dying(b) then
          local ax, ay, az = game.pos(a)
          local bx, by, bz = game.pos(b)
          local dx, dy, dz = ax - bx, ay - by, az - bz
          if dx * dx + dy * dy + dz * dz < TOUCH * TOUCH and speed[a] ~= speed[b] then
            local thief, victim = a, b
            if speed[b] > speed[a] then
              thief, victim = b, a
            end
            if count[victim] > 0 and game.frame() >= safeUntil[victim] then
              count[victim] = count[victim] - 1
              count[thief] = count[thief] + 1
              safeUntil[victim] = game.frame() + SAFE
              game.show(thief, "Stole 1 from " .. name(victim), 40)
              game.show(victim, name(thief) .. " stole 1", 40)
              noteUntil[thief] = game.frame() + 40
              noteUntil[victim] = game.frame() + 40
            end
          end
        end
      end
    end
    if left <= 0 then
      finish(list)
    end
  end
  if game.frame() % 10 == 0 then
    for i = 1, #list do
      local p = list[i]
      if over then
        game.show(p, result, 30)
      elseif game.frame() >= noteUntil[p] then
        game.show(p, clock(left) .. board(list), 30)
      end
    end
  end
end

function on_leave(p)
  last[p] = nil
end
