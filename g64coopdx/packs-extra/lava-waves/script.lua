-- Lava Waves: the floor is lava. A sea of lava rises and falls in waves, and climbs through the level. A glove under
-- it dies. Get high before each crest, and race to the exit.
--
-- The waves' middle starts DEPTH below the level's start. The lava's height is that middle plus a wave of AMP up and
-- down, one wave every wave time (period()). After the head start (grace()) the middle rises to AMP below the level's
-- exit in the level's number of frames (LEVELS), so the crests stop just below the exit. Once it rises, a longer head
-- start doesn't stop it. A new wave time goes on from the same point of the wave.
-- A glove dies when the lava is DEEP above its feet: the lava shows at the glove before the death. The waves go on
-- while the glove dies. Once the glove is back at its checkpoint, the middle falls to put the crests DRAIN below that
-- checkpoint. A player who dies again at the same checkpoint drains it DRAIN deeper each time. So a level never locks
-- a player out. A player who comes into the level later also lowers it below where they start.
-- Each player's screen shows the head start's seconds, then how far below their glove the lava is, in meters of 20
-- units.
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
local DEPTH = 260   -- how far below the start the middle starts
local AMP = 90      -- how far a wave goes up and down from the middle
local DRAIN = 60    -- how far below a checkpoint a death puts the crests
local BELOW_EXIT = 30
local DEEP = 8      -- how far above a glove's feet the lava kills it
local METER = 20    -- game units in a meter on the screen

-- Frames before the middle rises: the option HEAD START, 10 seconds unless the host sets it.
local function grace()
  return game.option(0, "HEAD START", 10, 0, 60, 5, "S") * 20
end

-- Frames from one crest to the next: the option WAVE TIME, 15 seconds unless the host sets it.
local function period()
  return game.option(1, "WAVE TIME", 15, 5, 30, 1, "S") * 20
end

local frames = LEVELS[game.level()]
local middle, top, rise, started
local rising = false
local waveStart, wave  -- the frame the wave's count starts from, and its wave time
local lastCheckpoint, streak = {}, {}
local drain = {}    -- by player: the checkpoint's height and the depth the crests fall to once their glove is back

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
  waveStart, wave = started, period()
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
  drain[p] = {y, DRAIN * streak[p]}
end

-- The line on player p's screen: the head start's seconds, then the lava's depth below the glove.
local function status(p, lava)
  local left = started + grace() - game.frame()
  if not rising and left > 0 then
    game.show(p, "Lava Waves   Rises in " .. (left + 19) // 20, 30)
    return
  end
  local x, y, z = game.pos(p)
  if y then
    game.show(p, "Lava Waves   " .. math.max(0, math.floor((y - lava) / METER)) .. " m below", 30)
  end
end

function on_frame()
  if not middle then
    return
  end
  if not rising and game.frame() - started > grace() then
    rising = true
  end
  if rising and middle < top then
    middle = middle + rise
    if middle > top then
      middle = top
    end
  end
  -- A glove that is back from its death drains the lava below its checkpoint.
  for p = 0, 15 do
    if drain[p] and (not game.has_player(p) or not game.dying(p)) then
      if game.has_player(p) then
        lower_to(drain[p][1], drain[p][2])
      end
      drain[p] = nil
    end
  end
  local lava = height()
  game.set_surface("lava", lava)
  local f = game.frame()
  for p = 0, 15 do
    if game.has_player(p) and not game.dying(p) then
      local x, y, z = game.pos(p)
      if y and y + DEEP < lava then
        game.kill(p)
      elseif f % 10 == 0 then
        status(p, lava)
      end
    end
  end
end
