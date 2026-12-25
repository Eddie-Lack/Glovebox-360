-- Lava Waves: the floor is lava. A sea of lava rises and falls in waves, and climbs through the level. A glove under
-- it dies. Get high before each crest, and race to the exit.
--
-- The waves' middle starts DEPTH below the level's start. The lava's height is that middle plus a wave of AMP up and
-- down, one wave every wave time (period()). After the head start (grace()) the middle rises to AMP below the level's
-- exit in the level's number of frames (LEVELS), so the crests stop just below the exit. Once it rises, a longer head
-- start doesn't stop it. A new wave time goes on from the same point of the wave.
-- A glove dies when the lava is DEEP above its feet: the lava shows at the glove before the death.
-- A player comes back at their own checkpoint while that is dry: DRY or more above the crests. Otherwise they come back
-- at the lowest dry checkpoint that another player has, or else at the lowest dry place where another player stood
-- last. With no dry place in the level, the crests sink to DRAIN below the highest checkpoint before the glove is back.
-- Each time the same player needs this at the same checkpoint, they sink DRAIN deeper. So a level never locks a player
-- out, and one player's death seldom moves the lava that the others run from.
-- Each player's screen shows the head start's seconds, then how far the lava is from killing their glove, in meters of
-- 20 units. Within ALARM meters it shows tenths and ticks, faster and faster. The gauge beside it (gauge()) shows the
-- lava, the glove's feet and the next crest.
-- A player who comes into the level later also lowers it below where they start.
-- All the players of a level share its lava. The rules for deaths are the same as in Flood (packs/flood).

-- The levels with lava waves, by number, and the frames (20 a second) the middle takes to rise. They climb from the
-- start to the exit, as in Flood. The others play as usual.
-- exit: the height that counts as the exit's, where the exit's own doesn't: Carnival 1's hangs high in the sky, and a
-- rocket that stands at this height flies to it.
local LEVELS = {
  [10] = {frames = 2400},  -- Atlantis 1
  [11] = {frames = 2800},  -- Atlantis 2
  [15] = {frames = 3400, exit = 78},  -- Carnival 1
  [21] = {frames = 2600},  -- Pirates 2
  [27] = {frames = 2800},  -- Prehistoric 3
  [31] = {frames = 2800},  -- Fear 2
  [32] = {frames = 3400},  -- Fear 3
  [37] = {frames = 3400},  -- Space 3
}
-- The surface takes the color of the level's fog where it is far away, and its corners always are. So the fog has the
-- surface's own color, and starts far from the player.
local FOG = 0xF5640A
local DEPTH = 260   -- how far below the start the middle starts
local AMP = 90      -- how far a wave goes up and down from the middle
local DRY = 90      -- a place this far above the crests is dry. A checkpoint is about 50 above the ground
local DRAIN = 120   -- how far below a checkpoint a death takes the crests
local SINK = 10     -- how far it sinks in a frame
local SINK_AFTER = 40  -- frames from a death until it sinks
local BELOW_EXIT = 30
local DEEP = 8      -- how far above a glove's feet the lava kills it
local MOVED = 20     -- frames that the script holds the camera after a move
local METER = 20    -- game units in a meter on the screen
local ALARM = 2     -- meters

-- Frames before the middle rises: the option HEAD START, 10 seconds unless the host sets it.
local function grace()
  return game.option(0, "HEAD START", 10, 0, 60, 5, "S") * 20
end

-- Frames from one crest to the next: the option WAVE TIME, 15 seconds unless the host sets it.
local function period()
  return game.option(1, "WAVE TIME", 15, 5, 30, 1, "S") * 20
end

local level = LEVELS[game.level()]
local middle, top, rise, started
local lava             -- the lava's height in this frame
local rising = false
local waveStart, wave  -- the frame the wave's count starts from, and its wave time
local sinkTo           -- the height that the middle sinks to now
local died = {}        -- by player: the frame of the death, until their glove is back
local planned = {}     -- by player: true once it is settled where they come back
local backAt = {}      -- by player: the place where they come back in place of their checkpoint: {x, y, z}
local stood = {}       -- by player: where their glove last stood: {x, y, z}
local moved = {}       -- by player: after a move, the frame that gives the camera back, and the ball's place until it is there
local lastCheckpoint, streak = {}, {}

-- The lava's height now: the middle plus the wave.
local function height()
  local f, want = game.frame(), period()
  if want ~= wave then
    -- The same point of the wave, at the new wave time.
    local t = (f - waveStart) % wave
    waveStart = f - t * want // wave
    wave = want
  end
  local t = (f - waveStart) % wave
  return middle + AMP * math.sin(t * 2 * math.pi / wave)
end

-- The height of the next crest.
local function next_crest()
  local f = game.frame()
  local left = (wave // 4 - (f - waveStart)) % wave    -- frames until it
  local up = rising and left or math.max(left - (started + grace() - f), 0)
  return math.max(math.min(middle + rise * up, top), middle) + AMP
end

local function begin(p)
  local x, y, z = game.pos(p)
  if not y then
    return
  end
  middle = y - DEPTH
  local ex, ey = game.exit_pos()
  top = (level.exit or ey or y + 300) - BELOW_EXIT - AMP
  if top < middle then
    top = middle
  end
  rise = (top - middle) / level.frames
  started = game.frame()
  waveStart, wave = started, period()
  game.tips(false)
  game.set_fog(996, 1000, FOG)
end

function on_join(p)
  if not level then
    return
  end
  if not middle then
    begin(p)
  else
    -- A player who comes later starts above the lava too.
    local x, y, z = game.pos(p)
    if y and middle > y - DEPTH then
      middle = y - DEPTH
    end
  end
  game.show(p, "Lava Waves", 60)
end

function on_leave(p)
  died[p], planned[p], backAt[p], stood[p], moved[p] = nil, nil, nil, nil, nil
end

function on_death(p)
  if not middle then
    return
  end
  died[p] = game.frame()
  planned[p], backAt[p] = nil, nil
end

-- Settles where dead player p comes back, and lets the lava sink when no place is dry.
local function plan(p)
  planned[p] = true
  local x, y, z = game.checkpoint(p)
  -- A place that the crests never reach is dry too.
  local dry = math.min(middle + AMP + DRY, top + AMP + 65)
  local dryGround = math.min(middle + AMP + DRY, top + AMP + 15)
  if not y or y >= dry then
    return
  end
  local low, high, near    -- the lowest dry checkpoint, the highest one, and the lowest dry place of another player
  for q = 0, 15 do
    if game.has_player(q) then
      local qx, qy, qz = game.checkpoint(q)
      if qy and qy >= dry and (not low or qy < low[2]) then
        low = {qx, qy, qz}
      end
      if qy and qy > (high and high[2] or y + 1) then
        high = {qx, qy, qz}
      end
      local s = stood[q]
      if s and q ~= p and not died[q] and s[2] >= dryGround and (not near or s[2] < near[2]) then
        near = {s[1], s[2], s[3]}
      end
    end
  end
  backAt[p] = low or near or high
  if low or near then
    return
  end
  y = high and high[2] or y
  if lastCheckpoint[p] == y then
    streak[p] = streak[p] + 1
  else
    lastCheckpoint[p], streak[p] = y, 1
  end
  sinkTo = math.min(sinkTo or middle, y - DRAIN * streak[p] - AMP)
end

-- Player p's glove goes to a place, with its ball. The camera goes along: it stands behind the glove as seen from the
-- exit, or at the first side from which the glove is in sight, and the game has it back after MOVED frames.
local function move(p, at)
  local x, y, z = at[1], at[2], at[3]
  game.place(p, x, y, z)
  local ex, ey, ez = game.exit_pos()
  local ux, uz = 0, 1
  if ex and (ex - x) ^ 2 + (ez - z) ^ 2 > 1 then
    local d = ((ex - x) ^ 2 + (ez - z) ^ 2) ^ 0.5
    ux, uz = (ex - x) / d, (ez - z) / d
  end
  local cx, cy, cz
  for k = 0, 7 do
    -- 0, 45, -45, 90 and so on, in degrees.
    local a = (k % 2 == 0 and -k or k + 1) // 2 * math.pi / 4
    local c, s = math.cos(a), math.sin(a)
    cx, cy, cz = x - 170 * (ux * c + uz * s), y + 90, z - 170 * (uz * c - ux * s)
    if game.sees(cx, cy, cz, x, y + 20, z) then
      break
    end
  end
  game.camera(p, cx, cy, cz, x, y + 20, z)
  moved[p] = {game.frame() + MOVED, at}
end

-- The frames after a move: the ball comes once it is free, and then the game's own camera.
local function after_move(p)
  local m = moved[p]
  if m[2] and game.ball_place(p, m[2][1], m[2][2] + 40, m[2][3]) then
    m[2] = nil
  end
  if game.frame() >= m[1] then
    game.camera(p)
    moved[p] = nil
  end
end

-- Player p's glove is back from its death.
local function come_back(p)
  if backAt[p] then
    move(p, backAt[p])
  end
  died[p], planned[p], backAt[p] = nil, nil, nil
end

-- The gauge at the right of player p's screen: METERS up and down from their glove's feet, which the white line shows.
-- The lava fills it from below. The mark of the next crest is yellow, and red when that crest would kill the glove.
local METERS = 6
local function gauge(p, y)
  local x, mid, half = 306, 128, 42
  local function at(h)
    return math.max(-half, math.min(half, (h - y - DEEP) / (METERS * METER) * half)) // 1
  end
  local now, crest = at(lava), next_crest()
  game.hud_box(p, x, mid, 10, 2 * half + 4, 0x000000, 150)
  if now > -half then
    game.hud_box(p, x, mid + (half - now) // 2, 8, now + half, FOG, 255)
  end
  game.hud_box(p, x, mid, 12, 1, 0xFFFFFF, 255)
  game.hud_box(p, x, mid - at(crest), 14, 2, crest > y + DEEP and 0xFF2020 or 0xFFE040, 255)
end

-- The line on player p's screen: the head start's seconds, then the lava's distance from killing the glove.
local function status(p)
  local left = started + grace() - game.frame()
  if not rising and left > 0 then
    game.show(p, "Lava Waves   Rises in " .. (left + 19) // 20, 30)
    return
  end
  local x, y, z = game.pos(p)
  local f = game.frame()
  if y and not game.dying(p) then
    local m = math.max(0, (y + DEEP - lava) / METER)
    if m < ALARM then
      if f % math.max(4, math.floor(m * 10)) == 0 then
        game.sound(p, "tick")
      end
      if f % 4 == 0 then
        game.show(p, "Lava Waves   " .. m * 10 // 1 / 10 .. " m below", 30)
      end
    elseif f % 10 == 0 then
      game.show(p, "Lava Waves   " .. math.floor(m) .. " m below", 30)
    end
  end
end

-- The computer's players (the Debug menu's Bots). In Atlantis 1 they walk its way from the start to the exit, x, y and
-- z of each place, and jump where they come no nearer. In the other levels they wander by themselves.
-- Each stops a while at every place, a later player for longer.
local ROUTE = {
  {-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}, {-40, 130, -1547}, {190, 153, -1775},
  {60, 153, -2016}, {-60, 153, -2256}, {80, 205, -2534}, {80, 211, -2691},
}
local bot = {}      -- by player: the place it walks to, how near it came, and the frames since

local function run_bots()
  for p = 0, 15 do
    if game.level() == 10 and game.has_player(p) and game.bot(p) then
      local x, y, z = game.pos(p)
      local b = bot[p]
      if not y or game.dying(p) then
        bot[p] = nil
        game.press(p)
      else
        if not b then
          -- At the start, or back from a death: the first place that is still ahead.
          b = {at = 1, near = 1e9, stuck = 0, wait = 0}
          bot[p] = b
          while b.at < #ROUTE and ROUTE[b.at][3] > z + 60 do
            b.at = b.at + 1
          end
        end
        local r = ROUTE[b.at]
        local d = ((r[1] - x) ^ 2 + (r[3] - z) ^ 2) ^ 0.5
        if d < b.near - 8 then
          b.near, b.stuck = d, 0
        else
          b.stuck = b.stuck + 1
        end
        if d < 45 and math.abs(r[2] - y) < 70 then
          game.press(p)
          b.wait = b.wait + 1
          if b.wait > p % 4 * 70 and b.at < #ROUTE then
            b.at, b.near, b.stuck, b.wait = b.at + 1, 1e9, 0, 0
          end
        else
          -- A jump, and a second one in the air.
          local c = game.frame() % 40
          local jump = b.stuck > 8 or r[2] > y + 25 and d < 200
          game.walk(p, r[1], r[3], jump and (c < 8 or c >= 12 and c < 18) and 0x8000 or 0)
        end
      end
    end
  end
end

function on_frame()
  if not middle then
    return
  end
  if not rising and game.frame() - started > grace() then
    rising = true
  end
  if sinkTo then
    middle = math.max(middle - SINK, sinkTo)
    if middle <= sinkTo then
      sinkTo = nil
    end
  elseif rising and middle < top then
    middle = math.min(middle + rise, top)
  end
  lava = height()
  game.set_surface("lava", lava)
  game.hud_clear()
  for p = 0, 15 do
    if game.has_player(p) then
      if died[p] and not planned[p] and (game.frame() - died[p] >= SINK_AFTER or not game.dying(p)) then
        plan(p)
      end
      if not game.dying(p) then
        if died[p] then
          come_back(p)
        end
        if moved[p] then
          after_move(p)
        end
        local x, y, z = game.pos(p)
        if y + DEEP < lava and not sinkTo then
          if game.kill(p) then
            game.effect("burst", x, lava, z)
          end
        else
          if game.on_ground(p) then
            local s = stood[p] or {}
            s[1], s[2], s[3] = x, y, z
            stood[p] = s
          end
          status(p)
          gauge(p, y)
        end
      end
    end
  end
  run_bots()
end
