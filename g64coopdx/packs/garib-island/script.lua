-- Garib Island: counts the garibs that each player takes, gives everyone a life once all of them are taken, and names
-- the player who takes the exit first.
--
-- The exit takes a player with their ball. The first one there ends the race. The level goes on for END frames, with
-- the winner's name and the counts on every screen. Then the exits work as usual. Alone there is no race.

local END = 120  -- 6 seconds, at 20 frames a second
-- The gloves' own colors, by player. Players 8 to 15 have those of 0 to 7.
local COLORS = {[0] = 0xFFFFFF, 0x60A0FF, 0x70FF70, 0xFFE040, 0xFF6060, 0xC070FF, 0xFFA040, 0x60FFFF}

-- Every game of the session runs the script, the hub's too. This one is for the island only.
local on = game.level() == 10
local count = {}      -- by player: the garibs that they took
local taken = 0
local full = false    -- all the garibs were taken
local winner, wonAt
local players = 0

function on_garib(p)
  count[p] = (count[p] or 0) + 1
  taken = taken + 1
end

-- A player at the exit. Inside a hook, only the script's own values and a few calls may be used.
function before_exit(p)
  if not on or players < 2 then
    return nil
  end
  winner = winner or p
  if not wonAt or game.frame() - wonAt < END then
    return false
  end
end

-- A row at the top with each player's count, and a second one at the bottom with more than 8 players.
local function draw()
  local list = {}
  for p = 0, 15 do
    if game.has_player(p) then
      list[#list + 1] = p
    end
  end
  players = #list
  game.hud_clear()
  if #list > 1 then
    for i = 1, #list do
      local low, n = i > 8, math.min(#list, 8)
      if low then
        n = #list - 8
      end
      local x = 160 + math.floor(((i - 1) % 8 - (n - 1) / 2) * 39)
      game.hud_text(-1, x, low and 228 or 13, "P" .. (list[i] + 1) .. " " .. (count[list[i]] or 0), COLORS[list[i] % 8])
    end
    if wonAt and game.frame() - wonAt < END then
      game.hud_box(-1, 160, 67, 190, 28, 0x101828, 180)
      game.hud_text(-1, 160, 72, "{" .. winner .. "} WINS", COLORS[winner % 8], 2)
    end
  end
end

-- ---- The players that the computer plays (the Debug menu's Bots): to the garibs, then with the ball to the exit.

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
    if b.goal ~= b.last then
      b.last, b.since = b.goal, f
    end
  end
  if b.goal >= 0 then
    -- A garib out of reach for 10 seconds waits.
    if f - b.since > 200 then
      b.skip[b.goal] = f + 400
    end
    local gx, gy, gz = game.garib(b.goal)
    go(p, gx, gy, gz)
  elseif game.has_ball(p) then
    local ex, ey, ez = game.exit_pos()
    if ex then
      go(p, ex, y, ez)
    end
  else
    go(p, game.ball_pos(p))
  end
end

function on_frame()
  if not on then
    return
  end
  local f = game.frame()
  if winner and not wonAt then
    wonAt = f
    local x, y, z = game.pos(winner)
    if x then
      game.effect("stars", x, y + 20, z)
    end
    game.sound(-1, "start")
  end
  if not full and taken > 0 and taken >= game.level_garibs() then
    full = true
    for p = 0, 15 do
      if game.has_player(p) then
        game.add_life(p)
      end
    end
    game.sound(-1, "life")
  end
  if f % 10 == 0 or f == wonAt then
    draw()
  end
  for p = 0, 15 do
    if f > 40 and game.has_player(p) and game.bot(p) and not game.dying(p) then
      run_bot(p)
    end
  end
end

-- The next player in this place starts with no garibs.
function on_leave(p)
  bots[p] = nil
  count[p] = nil
end
