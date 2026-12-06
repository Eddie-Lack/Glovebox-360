-- Lava Waves: the floor is lava. A sea of lava rises and falls in waves, and climbs through the level. A glove under
-- it dies. Get high before each crest, and race to the exit.
--
-- The waves' middle starts DEPTH below the level's start. The lava's height is that middle plus a wave of AMP up and
-- down, one wave every PERIOD frames. After GRACE frames the middle rises to AMP below the level's exit in the
-- level's number of frames (LEVELS), so the crests stop just below the exit.
-- A glove that dies goes back to its checkpoint, and the middle falls to put the crests DRAIN below that checkpoint.
-- A player who dies again at the same checkpoint drains it DRAIN deeper each time. So a level never locks a player
-- out. A player who comes into the level later also lowers it below where they start.
-- All the players of a level share its lava.

-- The levels with lava waves, by number, and the frames (20 a second) the middle takes to rise. They climb from the
-- start to the exit, as in Flood. The others play as usual.
local LEVELS = {
  [10] = 2400,  -- Atlantis 1
  [11] = 2800,  -- Atlantis 2
  [15] = 2200,  -- Carnival 1
  [21] = 2600,  -- Pirates 2
  [27] = 2800,  -- Prehistoric 3
  [31] = 2800,  -- Fear 2
  [32] = 3400,  -- Fear 3
  [37] = 3400,  -- Space 3
}
local GRACE = 200   -- frames before the middle rises
local DEPTH = 260   -- how far below the start the middle starts
local AMP = 90      -- how far a wave goes up and down from the middle
local PERIOD = 300  -- frames from one crest to the next
local DRAIN = 60    -- how far below a checkpoint a death puts the crests
local BELOW_EXIT = 30

local frames = LEVELS[game.level()]
local middle, top, rise, started
local lastCheckpoint, streak = {}, {}

-- The lava's height now: the middle plus the wave.
local function height()
  local t = (game.frame() - started) % PERIOD
  return middle + AMP * math.sin(t * 2 * math.pi / PERIOD)
end

local function begin(p)
  local x, y, z = game.pos(p)
  if not y then
    return
  end
  middle = y - DEPTH
  local ex, ey = game.exit_pos()
  top = (ey or y + 300) - BELOW_EXIT - AMP
  if top < middle then
    top = middle
  end
  rise = (top - middle) / frames
  started = game.frame()
end

-- The crests stay at least `below` under height y.
local function lower_to(y, below)
  local low = y - below - AMP
  if middle > low then
    middle = low
  end
end

function on_join(p)
  if not frames then
    return
  end
  if not middle then
    begin(p)
  else
    local x, y, z = game.pos(p)
    if y then
      lower_to(y, DEPTH - AMP)
    end
  end
  game.show(p, "Lava Waves", 60)
end

function on_death(p)
  if not middle then
    return
  end
  local x, y, z = game.checkpoint(p)
  if not y then
    return
  end
  if lastCheckpoint[p] == y then
    streak[p] = streak[p] + 1
  else
    lastCheckpoint[p] = y
    streak[p] = 1
  end
  lower_to(y, DRAIN * streak[p])
end

function on_frame()
  if not middle then
    return
  end
  if game.frame() - started > GRACE and middle < top then
    middle = middle + rise
    if middle > top then
      middle = top
    end
  end
  local lava = height()
  game.set_surface("lava", lava)
  for p = 0, 15 do
    if game.has_player(p) and not game.dying(p) then
      local x, y, z = game.pos(p)
      if y and y < lava then
        game.kill(p)
      end
    end
  end
end
