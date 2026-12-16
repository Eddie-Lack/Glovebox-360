-- Hunter: a dark glove with red eyes chases the nearest player. Its touch catches.
--
-- When every glove is in the level, the hunter comes out at the place farthest from all of them: one of the level's
-- garibs, or its exit, with ground under it. It waits there for the hunter's wait (hold()), and the screen counts it
-- down. Then it chases the nearest player who is still in play.
-- A caught player is out: their glove is gray and stands still until the round ends. The round ends when everyone is
-- caught. Everyone stays where they were caught for CAUGHT_HOLD, with the hunter beside them. Then everyone starts the
-- level again, and the hunter comes out again. Take every garib of the level: the hunter goes away, and the level's
-- exit opens.
-- The screen shows how long you have lived since the hunter started, and how far the hunter is, in meters of 20 units.
-- Horror shows no distance.
--
-- The packs Hunter 1 to Hunter 6 and Horror have this same script. Only the two lines below differ.
local DIFFICULTY = 2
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

-- Frames the hunter waits where it came out: the option HUNTER WAITS, 5 seconds unless the host sets it.
local function hold()
  return game.option(0, "HUNTER WAITS", 5, 0, 30, 1, "S") * 20
end

local NAME = HORROR and "Horror" or ("Hunter " .. DIFFICULTY)
local on = LEVELS[game.level()] ~= nil

local phase = "wait"  -- "wait": the hunter isn't out; "hunt"; "caught": everyone is caught; "done": every garib taken
local caughtUntil = 0 -- in "caught", the frame the level starts again
local settle = {}     -- the frame from which a player counts as in the level
local restart = {}    -- true for a player who must start the level again
local caughtAt = {}   -- how long a caught player lived, in frames
local roundStart = 0  -- the frame the hunter starts to move
local lived = {}      -- how long each player lived in the last round, in frames

if HORROR then
  game.first_person("steady")
  game.set_fog(940, 1000, 0x000000)
end
if on then
  game.lock_exit(true)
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
  local wait = hold()
  game.hunter(0, DIFFICULTY, place[1], place[2], place[3], wait)
  phase = "hunt"
  roundStart = game.frame() + wait
  caughtAt = {}
end

-- Everyone is caught: everyone starts the level again, and the hunter waits.
local function end_round()
  game.hunter(0)
  for p = 0, 15 do
    if game.has_player(p) then
      lived[p] = caughtAt[p] or (game.frame() - roundStart)
      game.set_out(p, false)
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

local function catch(p)
  caughtAt[p] = game.frame() - roundStart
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

local function finish()
  phase = "done"
  game.hunter(0)
  game.lock_exit(false)
  for p = 0, 15 do
    if game.has_player(p) then
      game.set_out(p, false)
    end
  end
end

local function status(p)
  local f = game.frame()
  if phase == "done" then
    game.show(p, NAME .. "   Exit open", 40)
  elseif phase == "hunt" and f < roundStart then
    game.show(p, NAME .. "   Runs in " .. ((roundStart - f + 19) // 20), 40)
  elseif (phase == "hunt" or phase == "caught") and caughtAt[p] then
    game.show(p, NAME .. "   Caught " .. clock(caughtAt[p]), 40)
  elseif phase == "hunt" then
    local d = not HORROR and distance(p)
    game.show(p, NAME .. "   " .. clock(f - roundStart) .. (d and ("   " .. d .. " m") or ""), 40)
  elseif lived[p] then
    game.show(p, NAME .. "   Caught " .. clock(lived[p]), 40)
  else
    game.show(p, NAME, 40)
  end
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
  settle[p] = nil
  restart[p] = nil
  caughtAt[p] = nil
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
      end
    end
  elseif phase == "caught" and f >= caughtUntil then
    end_round()
  end
  -- The text every second, the countdown on its seconds, a near hunter's distance four times a second, and a catch at
  -- once.
  local every = f % 20 == 0 or (phase == "hunt" and f < roundStart and (roundStart - f) % 20 == 0)
  for p = 0, 15 do
    if game.has_player(p) then
      local near = not HORROR and phase == "hunt" and f >= roundStart and f % 5 == 0 and not caughtAt[p] and
                   (distance(p) or NEAR) < NEAR
      if every or near or (caughtAt[p] and caughtAt[p] == f - roundStart) then
        status(p)
      end
    end
  end
end
