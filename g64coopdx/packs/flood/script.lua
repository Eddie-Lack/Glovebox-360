-- Flood: water or lava rises through the level from below. A glove under it dies. Race to the exit.
--
-- The flood starts DEPTH below the level's start and waits for the head start (grace()). Then it rises to the height
-- of the level's exit in the level's number of frames (LEVELS), and stops just below the exit. Once it rises, a
-- longer head start doesn't stop it.
-- A glove dies when the flood is DEEP above its feet: the water shows at the glove before the death.
-- A player comes back at their own checkpoint while that is dry: DRY or more above the flood. Otherwise they come back
-- at the lowest dry checkpoint that another player has, or else at the lowest dry place where another player stood
-- last. With no dry place in the level, the flood sinks to DRAIN below the highest checkpoint before the glove is back.
-- Each time the same player needs this at the same checkpoint, it sinks DRAIN deeper. So a level never locks a player
-- out, and one player's death seldom moves the flood that the others run from.
-- Each player's screen shows the head start's seconds, then how far the flood is from killing their glove, in meters
-- of 20 units. Within ALARM meters it shows tenths and ticks, faster and faster.
-- A player who comes into the level later also lowers it to DEPTH below where they start.
-- All the players of a level share its flood.

-- The levels with a flood, by number, and the frames (20 a second) the flood takes from its start to the exit's
-- height. These levels climb from the start to the exit. The others play as usual.
-- exit: the height that counts as the exit's, where the exit's own doesn't: Carnival 1's hangs high in the sky, and a
-- rocket that stands at this height flies to it.
local LEVELS = {
  [10] = {kind = "water", frames = 2400},  -- Atlantis 1
  [11] = {kind = "water", frames = 2800},  -- Atlantis 2
  [15] = {kind = "water", frames = 3400, exit = 78},  -- Carnival 1
  [21] = {kind = "water", frames = 2600},  -- Pirates 2
  [27] = {kind = "lava", frames = 2800},   -- Prehistoric 3
  [31] = {kind = "lava", frames = 2800},   -- Fear 2
  [32] = {kind = "lava", frames = 3400},   -- Fear 3
  [37] = {kind = "lava", frames = 3400},   -- Space 3
}
-- The surface takes the color of the level's fog where it is far away, and its corners always are. So the fog has the
-- surface's own color, and starts far from the player.
local FOG = {water = 0x3278DC, lava = 0xF5640A}
local DEPTH = 150   -- how far below the start it starts
local DRY = 110     -- a place this far above the flood is dry. A checkpoint is about 50 above the ground
local DRAIN = 150   -- how far below a checkpoint a death takes it
local SINK = 10     -- how far it sinks in a frame
local SINK_AFTER = 40  -- frames from a death until it sinks
local BELOW_EXIT = 30
local DEEP = 8      -- how far above a glove's feet the flood kills it
local MOVED = 20     -- frames that the script holds the camera after a move
local METER = 20    -- game units in a meter on the screen
local ALARM = 2     -- meters

-- Frames before the flood rises: the option HEAD START, 10 seconds unless the host sets it.
local function grace()
  return game.option(0, "HEAD START", 10, 0, 60, 5, "S") * 20
end

local level = LEVELS[game.level()]
local flood, top, rise, started
local rising = false
local sinkTo           -- the height that the flood sinks to now
local died = {}        -- by player: the frame of the death, until their glove is back
local planned = {}     -- by player: true once it is settled where they come back
local backAt = {}      -- by player: the place where they come back in place of their checkpoint: {x, y, z}
local stood = {}       -- by player: where their glove last stood: {x, y, z}
local moved = {}       -- by player: after a move, the frame that gives the camera back, and the ball's place until it is there
local lastCheckpoint, streak = {}, {}
local name = level and (level.kind == "lava" and "Lava" or "Flood")

local function begin(p)
  local x, y, z = game.pos(p)
  if not y then
    return
  end
  flood = y - DEPTH
  local ex, ey = game.exit_pos()
  top = (level.exit or ey or y + 300) - BELOW_EXIT
  if top < flood then
    top = flood
  end
  rise = (top - flood) / level.frames
  started = game.frame()
  game.tips(false)
  game.set_fog(996, 1000, FOG[level.kind])
end

function on_join(p)
  if not level then
    return
  end
  if not flood then
    begin(p)
  else
    -- A player who comes later starts above the flood too.
    local x, y, z = game.pos(p)
    if y and flood > y - DEPTH then
      flood = y - DEPTH
    end
  end
  game.show(p, name, 60)
end

function on_leave(p)
  died[p], planned[p], backAt[p], stood[p], moved[p] = nil, nil, nil, nil, nil
end

function on_death(p)
  if not flood then
    return
  end
  died[p] = game.frame()
  planned[p], backAt[p] = nil, nil
end

-- Settles where dead player p comes back, and lets the flood sink when no place is dry.
local function plan(p)
  planned[p] = true
  local x, y, z = game.checkpoint(p)
  -- A place that the flood never reaches is dry too.
  local dry = math.min(flood + DRY, top + 65)
  local dryGround = math.min(flood + DRY, top + 15)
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
  sinkTo = math.min(sinkTo or flood, y - DRAIN * streak[p])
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

-- The line on player p's screen: the head start's seconds, then the flood's distance from killing the glove.
local function status(p)
  local left = started + grace() - game.frame()
  if not rising and left > 0 then
    game.show(p, name .. "   Rises in " .. (left + 19) // 20, 30)
    return
  end
  local x, y, z = game.pos(p)
  local f = game.frame()
  if y and not game.dying(p) then
    local m = math.max(0, (y + DEEP - flood) / METER)
    if m < ALARM then
      if f % math.max(4, math.floor(m * 10)) == 0 then
        game.sound(p, "tick")
      end
      if f % 4 == 0 then
        game.show(p, name .. "   " .. m * 10 // 1 / 10 .. " m below", 30)
      end
    elseif f % 10 == 0 then
      game.show(p, name .. "   " .. math.floor(m) .. " m below", 30)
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
  if not flood then
    return
  end
  if not rising and game.frame() - started > grace() then
    rising = true
  end
  if sinkTo then
    flood = math.max(flood - SINK, sinkTo)
    if flood <= sinkTo then
      sinkTo = nil
    end
  elseif rising and flood < top then
    flood = math.min(flood + rise, top)
  end
  game.set_surface(level.kind, flood)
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
        if y + DEEP < flood and not sinkTo then
          if game.kill(p) then
            game.effect(level.kind == "lava" and "burst" or "splash", x, flood, z)
          end
        else
          if game.on_ground(p) then
            local s = stood[p] or {}
            s[1], s[2], s[3] = x, y, z
            stood[p] = s
          end
          status(p)
        end
      end
    end
  end
  run_bots()
end
