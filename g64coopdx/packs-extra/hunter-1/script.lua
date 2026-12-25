-- Hunter: a dark glove with red eyes chases the nearest player. Its touch catches.
--
-- When every glove is in the level, the hunter comes out at the place farthest from all of them: one of the level's
-- garibs, or its exit, with ground under it. It waits there for the hunter's wait (hold()), and the screen counts it
-- down. Then it chases the nearest player who is still in play.
-- A caught player is out: their glove is gray, stands still and can't be hurt. After CAUGHT_HOLD they watch the player
-- that the hunter chases. After the option BACK AFTER (back()) they start the level again and are back in play. The
-- round ends when everyone is out at once. Everyone stays where they were caught for CAUGHT_HOLD, with the hunter
-- beside the last one. Then everyone starts the level again, and the hunter comes out again. Take every garib of the
-- level: the hunter goes away, and the level's exit opens.
-- The screen shows how long you have lived since the hunter started or since you came back, and how far the hunter is,
-- in meters of 20 units. Horror shows no distance. When the hunter is near, the player hears ticks and sees red edges,
-- faster the nearer it is. Between rounds the screen shows each player's best time in this level.
-- In Horror a catch turns the player's view to the hunter, and nobody sees name tags.
--
-- The packs Hunter 1 to Hunter 6 and Horror have this same script. Only the two lines below differ.
local DIFFICULTY = 1
local HORROR = false

-- The levels with a hunter: the worlds' three levels, by number.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local SETTLE = 20   -- frames after a glove comes into play before the hunter may come out
local HIGH = 400    -- a place this far above its ground is too high to come out at
local CAUGHT_HOLD = 40  -- frames everyone stays caught before the level starts again
local METER = 20    -- game units in a meter on the screen
local NEAR = 25     -- meters: nearer than this, the distance shows four times a second
-- Meters: nearer than this, the player hears the hunter. The slow ones follow all the time, so they are heard later.
local HEAR = DIFFICULTY <= 2 and 10 or 20
local CLEAR = 600   -- a caught player comes back when the hunter is at least this far from the level's start

-- Frames the hunter waits where it came out: the option HUNTER WAITS. Unless the host sets it, 10 seconds for the
-- hunters that are faster than a glove, and 5 for the others.
local function hold()
  local fast = DIFFICULTY == 4 or DIFFICULTY == 5
  return game.option(0, "HUNTER WAITS", fast and 10 or 5, 0, 30, 1, "S") * 20
end

-- Frames a caught player is out: the option BACK AFTER, 30 seconds unless the host sets it. At 0 they are out until the
-- round ends.
local function back()
  return game.option(1, "BACK AFTER", 30, 0, 60, 5, "S") * 20
end

local NAME = HORROR and "Horror" or ("Hunter " .. DIFFICULTY)
local on = LEVELS[game.level()] ~= nil

local phase = "wait"  -- "wait": the hunter isn't out; "hunt"; "caught": everyone is caught; "done": every garib taken
local caughtUntil = 0 -- in "caught", the frame the level starts again
local settle = {}     -- the frame from which a player counts as in the level
local restart = {}    -- true for a player who must start the level again
local caughtAt = {}   -- how long a caught player lived, in frames
local outFrom = {}    -- the frame a player who is out was caught
local since = {}      -- the frame a player came back in this round
local roundStart = 0  -- the frame the hunter starts to move
local best = {}       -- each player's longest life in this level, in frames
local beatAt = {}     -- the frame of a player's last tick
local camera = {}     -- Horror: where a caught player's camera stands
local home            -- where the first glove stood when the hunter first came out: the level's start

if HORROR then
  game.first_person("steady")
  game.set_fog(940, 1000, 0x000000)
  game.hide_names(true)
end
if on then
  game.lock_exit(true)
  game.tips(false)
end

local function clock(frames)
  local s = frames // 20
  return (s // 60) .. ":" .. string.format("%02d", s % 60)
end

local function in_play(p)
  return game.has_player(p) and not game.out(p)
end

-- The place farthest from every glove, across the ground: a garib's or the exit's, with ground under it, at the
-- ground's height. Nothing in a level without such a place.
local function far_place()
  local best, bestD
  local function try(x, y, z)
    local gy = game.ground(x, y, z)
    if not gy or y - gy > HIGH then
      return
    end
    local d
    for p = 0, 15 do
      if game.has_player(p) then
        local px, py, pz = game.pos(p)
        local dx, dz = x - px, z - pz
        local dd = dx * dx + dz * dz
        if not d or dd < d then
          d = dd
        end
      end
    end
    if d and (not bestD or d > bestD) then
      best, bestD = {x, gy, z}, d
    end
  end
  for k = 0, (game.garib_count() or 0) - 1 do
    local x, y, z = game.garib(k)
    if x then
      try(x, y, z)
    end
  end
  local ex, ey, ez = game.exit_pos()
  if ex then
    try(ex, ey, ez)
  end
  return best
end

local function start_hunt()
  local place = far_place()
  if not place then
    return
  end
  for p = 0, 15 do
    if not home and game.has_player(p) then
      home = {game.pos(p)}
    end
  end
  local wait = hold()
  game.hunter(0, DIFFICULTY, place[1], place[2], place[3], wait)
  phase = "hunt"
  roundStart = game.frame() + wait
  caughtAt, outFrom, since = {}, {}, {}
end

-- Horror: the cameras of the players just caught follow the hunter.
local function run_cameras()
  local hx, hy, hz = game.hunter_pos(0)
  for p = 0, 15 do
    local c = camera[p]
    if c and hx then
      game.camera(p, c[1], c[2], c[3], hx, hy + 24, hz)
    end
  end
end

-- Player p sees their own game again.
local function own_view(p)
  game.watch(p)
  game.camera(p)
  camera[p] = nil
end

-- Everyone is caught: everyone starts the level again, and the hunter waits.
local function end_round()
  game.hunter(0)
  for p = 0, 15 do
    if game.has_player(p) then
      own_view(p)
      game.set_out(p, false)
      outFrom[p] = nil
      restart[p] = true
    end
  end
  phase = "wait"
end

-- The last player in play is caught: everyone stays as they are for CAUGHT_HOLD, then the round ends.
local function all_caught()
  phase = "caught"
  caughtUntil = game.frame() + CAUGHT_HOLD
end

-- Horror: player p looks at the hunter who caught them. The camera stands beside their gray glove, or on its other side
-- or nearer when a wall is in the way.
local function face_hunter(p)
  local hx, hy, hz = game.hunter_pos(0)
  local x, _, z = game.pos(p)
  local dx, dz = x - hx, z - hz
  local d = math.sqrt(dx * dx + dz * dz)
  if d < 1 then
    dx, dz, d = 1, 0, 1
  end
  dx, dz = dx / d, dz / d
  for i = 1, 8 do
    local side = i % 2 == 0 and 0.7 or -0.7
    local far = 100 - 10 * i
    local cx, cz = hx + (dx * 0.7 - dz * side) * far, hz + (dz * 0.7 + dx * side) * far
    if i == 8 or game.sees(hx, hy + 30, hz, cx, hy + 30, cz) then
      camera[p] = {cx, hy + 30, cz}
      return
    end
  end
end

local function catch(p)
  local f = game.frame()
  caughtAt[p] = f - (since[p] or roundStart)
  outFrom[p] = f
  best[p] = math.max(best[p] or 0, caughtAt[p])
  game.sound(p, "boom")
  if HORROR then
    face_hunter(p)
  else
    local x, y, z = game.pos(p)
    game.effect("burst", x, y + 15, z)
  end
  game.set_out(p, true)
  local others = 0
  for q = 0, 15 do
    if q ~= p and in_play(q) then
      others = others + 1
    end
  end
  if others == 0 then
    all_caught()
  end
end

-- How far the hunter is from player p's glove, in whole meters, or nothing.
local function distance(p)
  local hx, hy, hz = game.hunter_pos(0)
  local x, y, z = game.pos(p)
  if not hx or not x then
    return nil
  end
  local dx, dy, dz = hx - x, hy - y, hz - z
  return math.floor(math.sqrt(dx * dx + dy * dy + dz * dz) / METER)
end

-- The players who are out: each watches the player the hunter chases, or another one in play, and is back after a time.
local function run_out()
  local f, time = game.frame(), back()
  local seen = game.hunter_target(0)
  for p = 0, 15 do
    if not seen and game.has_player(p) and in_play(p) then
      seen = p
    end
  end
  for p = 0, 15 do
    if outFrom[p] and seen then
      local out = f - outFrom[p]
      if out == CAUGHT_HOLD then
        own_view(p)
      end
      if out >= CAUGHT_HOLD then
        game.watch(p, seen)
      end
      local hx, _, hz = game.hunter_pos(0)
      if time > 0 and out >= time and hx and (hx - home[1]) ^ 2 + (hz - home[3]) ^ 2 > CLEAR * CLEAR then
        own_view(p)
        game.set_out(p, false)
        restart[p] = true
        caughtAt[p], outFrom[p], since[p] = nil, nil, f
        game.sound(p, "start")
      end
    end
  end
end

-- A tick and red edges for player p while the hunter is near.
local function warn(p)
  local f = game.frame()
  local d = phase == "hunt" and f >= roundStart and not caughtAt[p] and not game.dying(p) and distance(p)
  local last = beatAt[p]
  if last and f - last == 3 then
    game.hud_clear(p)
  end
  if d and d < HEAR and f - (last or 0) >= math.max(5, d * 30 // HEAR) then
    beatAt[p] = f
    game.sound(p, "tick")
    game.hud_clear(p)
    local alpha = 230 - d * 130 // HEAR
    game.hud_box(p, 4, 120, 8, 240, 0xFF2010, alpha)
    game.hud_box(p, 316, 120, 8, 240, 0xFF2010, alpha)
    game.hud_box(p, 160, 4, 304, 8, 0xFF2010, alpha)
    game.hud_box(p, 160, 236, 304, 8, 0xFF2010, alpha)
  end
end

local function finish()
  phase = "done"
  local hx, hy, hz = game.hunter_pos(0)
  if hx then
    game.effect("explosion", hx, hy + 20, hz)
  end
  game.sound(-1, "start")
  game.hunter(0)
  game.lock_exit(false)
  for p = 0, 15 do
    if game.has_player(p) then
      own_view(p)
      game.set_out(p, false)
      outFrom[p] = nil
      local x, y, z = game.pos(p)
      game.effect("stars", x, y + 20, z)
    end
  end
end

-- A glove that is out isn't hurt and doesn't die.
function before_hurt(p)
  return not outFrom[p]
end

function before_death(p)
  return not outFrom[p]
end

local function status(p)
  local f = game.frame()
  local text = ""
  if phase == "done" then
    text = "   Exit open"
  elseif phase ~= "wait" and caughtAt[p] then
    local left = outFrom[p] + back() - f
    text = "   Caught " .. clock(caughtAt[p])
    if phase == "hunt" and back() > 0 and left > 0 then
      text = text .. "   Back in " .. (left + 19) // 20
    end
  elseif phase == "hunt" and f >= roundStart then
    local d = not HORROR and distance(p)
    text = "   " .. clock(f - (since[p] or roundStart)) .. (d and "   " .. d .. " m" or "")
  else
    if phase == "hunt" then
      text = "   Runs in " .. (roundStart - f + 19) // 20
    end
    if best[p] then
      text = text .. "   Best " .. clock(best[p])
    end
  end
  game.show(p, NAME .. text, 40)
end

function on_join(p)
  if not on then
    return
  end
  settle[p] = game.frame() + SETTLE
end

function on_leave(p)
  if not on then
    return
  end
  game.set_out(p, false)
  own_view(p)
  settle[p], restart[p], caughtAt[p], outFrom[p], since[p], best[p], beatAt[p] = nil, nil, nil, nil, nil, nil, nil
end

function on_frame()
  if not on then
    return
  end
  local f = game.frame()
  if phase ~= "done" then
    local total = game.level_garibs()
    for p = 0, 15 do
      local g = game.garibs(p)
      if total and total > 0 and g and g >= total then
        finish()
        break
      end
    end
  end
  for p = 0, 15 do
    if restart[p] then
      if not game.has_player(p) then
        restart[p] = nil
      elseif game.to_start(p) then
        restart[p] = nil
        settle[p] = f + SETTLE
      end
    end
  end
  if phase == "wait" then
    -- Every glove is in the level and has stood there for SETTLE frames.
    local here, ready = 0, 0
    for p = 0, 15 do
      if game.has_player(p) then
        here = here + 1
        if not game.dying(p) and not restart[p] and f >= (settle[p] or SETTLE) then
          ready = ready + 1
        end
      end
    end
    if here > 0 and ready == here then
      start_hunt()
    end
  elseif phase == "hunt" then
    local p = f >= roundStart and game.hunter_touch(0)
    if p then
      catch(p)
    end
    if phase == "hunt" then
      local left, here = 0, 0
      for q = 0, 15 do
        if game.has_player(q) then
          here = here + 1
          if not game.out(q) then
            left = left + 1
          end
        end
      end
      if here > 0 and left == 0 then
        all_caught()
      else
        run_out()
      end
    end
  elseif phase == "caught" and f >= caughtUntil then
    end_round()
  end
  run_cameras()
  -- The text every second, the countdown on its seconds, a near hunter's distance four times a second, and a catch at
  -- once.
  local every = f % 20 == 0 or (phase == "hunt" and f < roundStart and (roundStart - f) % 20 == 0)
  for p = 0, 15 do
    if game.has_player(p) then
      warn(p)
      local near = not HORROR and phase == "hunt" and f >= roundStart and f % 5 == 0 and not caughtAt[p] and
                   (distance(p) or NEAR) < NEAR
      if every or near or outFrom[p] == f then
        status(p)
      end
    end
  end
end

-- ---- The players that the computer plays (the Debug menu's Bots): each goes to the nearest garib and turns away from
-- a near hunter. With the exit open, they go there.

local bots, DIRS = {}, {}
local WAY = {{-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}}
for i = 0, 11 do
  DIRS[i + 1] = {math.cos(i * 0.5235988), math.sin(i * 0.5235988)}
end

-- The angle of a direction, near enough for a view: 0 along z, growing toward x.
local function angle(dx, dz)
  local ax, az = math.abs(dx), math.abs(dz)
  local r = math.min(ax, az) / (math.max(ax, az) + 0.000001)
  local a = r * (0.9724 - 0.1919 * r * r)
  a = ax > az and 1.5708 - a or a
  a = dz < 0 and 3.1416 - a or a
  return dx < 0 and -a or a
end

local function bot_goal(p, b, x, y, z, hx, hz)
  local f, near = game.frame(), nil
  if phase == "done" then
    b.x, b.y, b.z = game.exit_pos()
    return
  end
  if b.goal and f - b.from > 200 then
    b.skip[b.goal] = f + 600
  end
  local was = b.goal
  b.goal = nil
  for k = 0, game.garib_count() - 1 do
    local gx, gy, gz, free = game.garib(k)
    if free and f >= (b.skip[k] or 0) then
      local d = math.sqrt((gx - x) ^ 2 + (gz - z) ^ 2 + 4 * (gy - y) ^ 2)
      if hx then
        d = d + math.max(0, 500 - math.sqrt((gx - hx) ^ 2 + (gz - hz) ^ 2)) * 2
      end
      if not near or d < near then
        near, b.goal, b.x, b.y, b.z = d, k, gx, gy, gz
      end
    end
  end
  if b.goal ~= was then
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
  local hx, hy, hz = game.hunter_pos(0)
  if (f + p) % 10 == 0 or not b.x then
    bot_goal(p, b, x, y, z, hx, hz)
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
  local away = hx and math.sqrt((hx - x) ^ 2 + (hy - y) ^ 2 + (hz - z) ^ 2) or 9999
  if (f + p) % 4 == 0 or not b.dir then
    local top
    for i = 1, 12 do
      local ux, uz = DIRS[i][1], DIRS[i][2]
      local score, h = 60 * (ux * dx + uz * dz) / d, y
      if f < (b.turn or 0) then
        score = score + 40 * (uz * dx - ux * dz) / d * b.side
      end
      if away < 400 then
        score = score - (ux * (hx - x) + uz * (hz - z)) / (away + 1) * (400 - away) * 0.4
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
  if d < 50 and away > 200 then
    tx, tz = dx / d, dz / d
  end
  game.walk(p, x + tx * 200, z + tz * 200, jump and 0x8000 or 0)
  if HORROR then
    -- The view turns to where the bot goes, a part of the way each frame.
    b.lookX, b.lookZ = (b.lookX or tx) * 0.8 + tx * 0.2, (b.lookZ or tz) * 0.8 + tz * 0.2
    game.aim(p, angle(b.lookX, b.lookZ), -0.1)
  end
end

if on then
  local rules = on_frame
  function on_frame()
    rules()
    for p = 0, 15 do
      if game.has_player(p) and game.bot(p) and not game.dying(p) and not game.out(p) then
        run_bot(p)
      end
    end
  end
end
