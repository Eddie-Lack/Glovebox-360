-- Shrinking World: the level gets smaller again and again, then lava rises. The last player standing wins. Alone,
-- survive as long as you can.
--
-- A round lasts the round time (round_frames()). At its end the script asks for the session's next scale (SIZES) with
-- game.set_scale. Every level of the session then starts again at the new scale: everyone goes back to the level's
-- start, with the hearts they had. The map scaler can't change the scale of a level that runs. The last COUNT frames
-- count down on every screen.
-- At the smallest size the lava starts after HEAD frames, below the lowest player. It rises faster and faster, and
-- kills each glove under it, until the match is decided.
-- With two or more players in the level, each has the lives (lives()) for the whole match. A player who has lost them
-- all is out: their glove is gray, and they watch another player. When one player is left who isn't out, and who isn't
-- dying, that player wins. When the last ones go out within DRAW frames, nobody wins. A new match starts at the normal
-- size. The next player in a place that a player left has every life. When the others leave a player who is out,
-- the match ends with no winner.
-- Alone, one death ends the run. The time you lasted shows, with your best of the session. A new run starts at the
-- normal size.
-- What must last from one start of the level to the next is in the session's values:
--   0 and 1: each player's deaths in this match, 4 bits each (players 0 to 7, then 8 to 15)
--   2: the best run alone, in seconds
--   3: the seconds of the rounds of this match that have ended
--   4 and 5: the hearts each player had lost at the end of the last round, 2 bits each (players 0 to 7, then 8 to 15)
-- A new round time counts from the round that runs. A shorter one can end it at once. Fewer lives can put players
-- out at once.

-- The levels it plays in: the worlds' three levels, by number. Hubs, bosses and bonus levels play as usual.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local SIZES = {100, 70, 50, 35}  -- the scale of each round, in hundredths
local COUNT = 60      -- 3 seconds, at 20 frames a second
local SHOW_END = 120  -- frames the end of a match shows before the next one
local JOIN = 40       -- frames for everyone to come into the level
local DRAW = 20
local HEAD = 200
local DEEP = 8        -- how far above a glove the lava kills it
local FOG = 0xF5640A  -- the lava's own color: it takes the fog's where it is far away
-- The gloves' own colors, by player. Players 8 to 15 have those of 0 to 7.
local COLORS = {[0] = 0xFFFFFF, 0x60A0FF, 0x70FF70, 0xFFE040, 0xFF6060, 0xC070FF, 0xFFA040, 0x60FFFF}

-- Frames in a round: the option ROUND TIME, 30 seconds unless the host sets it.
local function round_frames()
  return game.option(0, "ROUND TIME", 30, 20, 180, 10, "S") * 20
end

-- Each player's lives in a match with others: the option LIVES, 3 unless the host sets it.
local function lives()
  return game.option(1, "LIVES", 3, 1, 7)
end

local on = LEVELS[game.level()] ~= nil
local size = game.scale()
local smallest = size <= SIZES[#SIZES]
local deaths = {}     -- by player, this match
local hearts = {}     -- by player: the hearts to start this round with, until they are set
local outAt = {}      -- by player: the frame of the last death
local past = game.session(3) -- the seconds of the rounds that have ended
local list = {}       -- the players in the level
local roundStart = 0  -- the frame at which this round started
local asked = false   -- the end of this round has been asked for
local ended           -- the frame at which the match ended, while its end shows
local winner          -- the player who won it, or nil
local ranFor          -- alone: the seconds the run lasted
local lava, speed     -- the lava's height and its rise in a frame

for p = 0, 15 do
  local k = p < 8 and 0 or 1
  deaths[p] = (game.session(k) >> (4 * (p % 8))) & 15
  hearts[p] = 3 - ((game.session(4 + k) >> (2 * (p % 8))) & 3)
end

local function clock(seconds)
  return string.format("%d:%02d", seconds // 60, seconds % 60)
end

-- The seconds this match has lasted.
local function seconds()
  return past + (game.frame() - roundStart) // 20
end

local function set_session(k, value)
  local now = game.session(k)
  if value ~= now then
    game.add_session(k, value - now)
  end
end

local function left_of(p)
  return math.max(lives() - deaths[p], 0)
end

-- Dying, or falling to a death that hasn't come yet.
local function lost(p)
  return game.dying(p) or game.health(p) < 1
end

local function look_for_players()
  list = {}
  local alive, last = 0, nil
  for p = 0, 15 do
    if game.has_player(p) then
      list[#list + 1] = p
      if left_of(p) > 0 then
        alive = alive + 1
        last = p
      end
    end
  end
  return alive, last
end

-- A new match: the deaths and rounds go back to 0, and the level to its normal size.
local function new_match()
  if asked then
    return
  end
  for _, k in ipairs({0, 1, 3, 4, 5}) do
    set_session(k, 0)
  end
  if size ~= SIZES[1] then
    asked = true
    game.set_scale(SIZES[1])
    return
  end
  for p = 0, 15 do
    deaths[p], outAt[p] = 0, nil
    if game.has_player(p) then
      game.set_out(p, false)
      game.watch(p)
      game.to_start(p)
    end
  end
  past, roundStart, asked, ended, winner = 0, game.frame(), false, nil, nil
end

local function end_match(p)
  ended, winner, asked = game.frame(), p, false
  if lava then
    game.set_surface("none")
    game.set_fog()
  end
  if p then
    local x, y, z = game.pos(p)
    game.effect("stars", x, y + 20, z)
  end
  game.sound(-1, "start")
end

function on_death(p)
  if not on or ended then
    return
  end
  if #list <= 1 then
    -- Alone: the run is over.
    ranFor = seconds()
    set_session(2, math.max(ranFor, game.session(2)))
    end_match(nil)
  elseif left_of(p) > 0 then
    deaths[p] = deaths[p] + 1
    game.add_session(p < 8 and 0 or 1, 1 << (4 * (p % 8)))
    outAt[p] = game.frame()
    game.sound(p, "bad")
  end
end

-- The match is over when at most one player is left. One who is dying may still lose the last life.
local function decide(alive, last)
  if #list < 2 then
    -- The others left a player who is out: nobody can win, and a new match starts.
    if alive == 0 and game.frame() >= 3 * JOIN then
      ranFor = nil
      end_match(nil)
    end
    return
  end
  if alive > 1 or last and lost(last) then
    return
  end
  if not last then
    -- The last ones went out together. The later one wins, unless it was almost the same moment.
    local second
    for i = 1, #list do
      local p = list[i]
      local at = outAt[p] or 0
      if not last or at > (outAt[last] or 0) then
        last, second = p, last
      elseif not second or at > (outAt[second] or 0) then
        second = p
      end
    end
    if (outAt[last] or 0) - (outAt[second] or 0) < DRAW then
      last = nil
    end
  end
  end_match(last)
end

-- The round's end: the level starts again at the next scale, and the script with it.
local function shrink()
  local lostHearts = {0, 0}
  for i = 1, #list do
    local p = list[i]
    if left_of(p) > 0 and #list > 1 then
      if lost(p) then
        return
      end
      local k = p < 8 and 1 or 2
      lostHearts[k] = lostHearts[k] | math.max(3 - game.health(p), 0) << (2 * (p % 8))
    end
  end
  set_session(4, lostHearts[1])
  set_session(5, lostHearts[2])
  game.add_session(3, (game.frame() - roundStart) // 20)
  for i = 1, #SIZES do
    if SIZES[i] < size then
      game.set_scale(SIZES[i])
      break
    end
  end
  asked = true
end

local function run_lava()
  if not lava then
    for i = 1, #list do
      local p = list[i]
      local _, y = game.pos(p)
      if left_of(p) > 0 and not lost(p) then
        lava = math.min(lava or y, y)
      end
    end
    if not lava then
      return
    end
    lava, speed = lava - 40, 0.1
    game.set_fog(996, 1000, FOG)
    game.sound(-1, "boom")
  end
  lava, speed = lava + speed, speed + 0.0004
  game.set_surface("lava", lava)
  for i = 1, #list do
    local p = list[i]
    local _, y = game.pos(p)
    if left_of(p) > 0 and lava > y + DEEP and not game.dying(p) then
      game.kill(p)
    end
  end
end

-- Each player's hearts from the last round, and the players who are out.
local function keep(p, last)
  if hearts[p] then
    if #list > 1 and hearts[p] < 3 and left_of(p) > 0 then
      game.set_health(p, hearts[p])
    end
    hearts[p] = nil
  end
  if #list > 1 and left_of(p) == 0 and not lost(p) then
    if not game.out(p) then
      game.set_out(p, true)
    end
    if last then
      game.watch(p, last)
    end
  end
end

-- A row at the top with each player's lives, and a second one at the bottom with more than 8 players.
local function row()
  for i = 1, #list do
    local low, n = i > 8, math.min(#list, 8)
    if low then
      n = #list - 8
    end
    local x, p = 160 + math.floor(((i - 1) % 8 - (n - 1) / 2) * 39), list[i]
    local have = left_of(p)
    game.hud_text(-1, x, low and 228 or 13, "P" .. (p + 1) .. " " .. have, have > 0 and COLORS[p % 8] or 0x707070)
  end
end

local function draw()
  local f = game.frame()
  local solo = #list == 1
  game.hud_clear()
  if not solo then
    row()
  end
  if ended then
    -- A match that the others left ends alone, without a run's time.
    solo = solo and ranFor ~= nil
    game.hud_box(-1, 160, solo and 76 or 67, 190, solo and 46 or 28, 0x101828, 180)
    if solo then
      game.hud_text(-1, 160, 72, "TIME " .. clock(ranFor or seconds()), 0xFFFFFF, 2)
      game.hud_text(-1, 160, 92, "BEST " .. clock(math.max(ranFor or 0, game.session(2))), 0xFFD040, 2)
    elseif winner then
      game.hud_text(-1, 160, 72, "{" .. winner .. "} WINS", COLORS[winner % 8], 2)
    else
      game.hud_text(-1, 160, 72, "DRAW", 0xFFFFFF, 2)
    end
    return
  end
  if solo then
    game.hud_text(-1, 160, 220, clock(seconds()), 0xFFFFFF, 2)
  end
  local left = round_frames() - (f - roundStart)
  if smallest then
    left = HEAD - (f - roundStart)
  end
  if left > 0 then
    local s = (left + 19) // 20
    if left <= COUNT then
      game.hud_text(-1, 160, 100, "" .. s, 0xFF5050, 3)
    else
      game.hud_text(-1, 160, 56, clock(s), smallest and 0xFF5050 or 0xFFFFFF, 2)
    end
  end
  local new = f - roundStart < 80
  game.hud_text(-1, 160, new and 100 or 70, "SIZE " .. size, 0xFFFFFF, new and 3 or 1)
end

-- ---- The players that the computer plays (the Debug menu's Bots): from garib to garib, and up when the lava comes.

local bots, DIRS = {}, {}
for i = 0, 11 do
  DIRS[i + 1] = {math.cos(i * 0.5235988), math.sin(i * 0.5235988)}
end

-- Steers bot p toward a place: around holes, up steps, and with a jump when it doesn't get on.
local function go(p, tx, ty, tz)
  local b, f = bots[p], game.frame()
  local x, y, z = game.pos(p)
  local step = 45 * size / 100
  if f % 20 == p then
    if b.x and (x - b.x) ^ 2 + (z - b.z) ^ 2 < 144 then
      b.jump, b.turn, b.side = f + 14, f + 25, -(b.side or 1)
    end
    b.x, b.z = x, z
  end
  local dx, dz = tx - x, tz - z
  local d = math.sqrt(dx * dx + dz * dz) + 0.01
  if d > 25 and ((f + p) % 4 == 0 or not b.dir) then
    local best
    for i = 1, 12 do
      local ux, uz = DIRS[i][1], DIRS[i][2]
      local score, h = 60 * (ux * dx + uz * dz) / d, y
      if f < (b.turn or 0) then
        score = score + 40 * (uz * dx - ux * dz) / d * b.side
      end
      for k = 1, 3 do
        local g = game.ground(x + ux * step * k, h + step, z + uz * step * k)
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
  if d < 25 then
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
    b.goal = nil
    for k = 0, game.garib_count() - 1 do
      local gx, gy, gz, free = game.garib(k)
      if gx and f >= (b.skip[k] or 0) and (free or smallest) and (not smallest or gy > y + 15) then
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
  if b.goal then
    -- A garib out of reach for 10 seconds waits.
    if f - b.since > 200 then
      b.skip[b.goal] = f + 400
    end
    local gx, gy, gz = game.garib(b.goal)
    go(p, gx, gy, gz)
  else
    game.press(p, f % 30 < 5 and 0x8000 or 0)
  end
end

function on_start()
  if on then
    game.tips(false)
    if size ~= SIZES[1] then
      game.sound(-1, "checkpoint")
    end
  end
end

function on_frame()
  if not on then
    return
  end
  local f = game.frame()
  local alive, last = look_for_players()
  if #list == 0 then
    return
  end
  if ended then
    if f - ended >= SHOW_END then
      new_match()
    end
  elseif f >= JOIN or #list > 1 then
    local left = round_frames() - (f - roundStart)
    if f >= JOIN then
      decide(alive, last)
    end
    for i = 1, #list do
      keep(list[i], last)
    end
    if smallest then
      left = HEAD - (f - roundStart)
      if left <= 0 and not ended then
        run_lava()
      end
    elseif left <= 0 and not asked and not ended then
      shrink()
    end
    if left <= COUNT and left > 0 and left % 20 == 0 then
      game.sound(-1, "tick")
    end
    for i = 1, #list do
      local p = list[i]
      if f - roundStart > 40 and game.bot(p) and not lost(p) and left_of(p) > 0 then
        run_bot(p)
      end
    end
  end
  if f % 5 == 0 and f >= JOIN or f == ended then
    draw()
  end
end

-- The next player in this place has every life. A match that has ended, or a round that ends, takes care of the
-- session's values itself.
function on_leave(p)
  bots[p] = nil
  if not on then
    return
  end
  if deaths[p] > 0 and not ended and not asked and
      game.add_session(p < 8 and 0 or 1, -(deaths[p] << (4 * (p % 8)))) then
    deaths[p], outAt[p] = 0, nil
  end
  game.set_out(p, false)
  game.watch(p)
end
