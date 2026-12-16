-- Flood: water or lava rises through the level from below. A glove under it dies. Race to the exit.
--
-- The flood starts DEPTH below the level's start and waits for the head start (grace()). Then it rises to the height
-- of the level's exit in the level's number of frames (LEVELS), and stops just below the exit. Once it rises, a
-- longer head start doesn't stop it.
-- A glove dies when the flood is DEEP above its feet: the water shows at the glove before the death. The flood goes on
-- rising while the glove dies. Once the glove is back at its checkpoint, the flood falls to DRAIN below that
-- checkpoint. A player who dies again at the same checkpoint drains it DRAIN deeper each time. So a level never locks
-- a player out.
-- Each player's screen shows the head start's seconds, then how far below their glove the flood is, in meters of 20
-- units.
-- A player who comes into the level later also lowers it to DEPTH below where they start.
-- All the players of a level share its flood.

-- The levels with a flood, by number, and the frames (20 a second) the flood takes from its start to the exit's
-- height. These levels climb from the start to the exit. The others play as usual.
local LEVELS = {
  [10] = {kind = "water", frames = 2400},  -- Atlantis 1
  [11] = {kind = "water", frames = 2800},  -- Atlantis 2
  [15] = {kind = "water", frames = 2200},  -- Carnival 1
  [21] = {kind = "water", frames = 2600},  -- Pirates 2
  [27] = {kind = "lava", frames = 2800},   -- Prehistoric 3
  [31] = {kind = "lava", frames = 2800},   -- Fear 2
  [32] = {kind = "lava", frames = 3400},   -- Fear 3
  [37] = {kind = "lava", frames = 3400},   -- Space 3
}
local DEPTH = 150   -- how far below the start it starts
local DRAIN = 150   -- how far below a checkpoint a death takes it
local BELOW_EXIT = 30
local DEEP = 8      -- how far above a glove's feet the flood kills it
local METER = 20    -- game units in a meter on the screen

-- Frames before the flood rises: the option HEAD START, 10 seconds unless the host sets it.
local function grace()
  return game.option(0, "HEAD START", 10, 0, 60, 5, "S") * 20
end

local level = LEVELS[game.level()]
local flood, top, rise, started
local rising = false
local lastCheckpoint, streak = {}, {}
local drain = {}    -- by player: the height the flood falls to once their glove is back
local name = level and (level.kind == "lava" and "Lava" or "Flood")

local function begin(p)
  local x, y, z = game.pos(p)
  if not y then
    return
  end
  flood = y - DEPTH
  local ex, ey = game.exit_pos()
  top = (ey or y + 300) - BELOW_EXIT
  if top < flood then
    top = flood
  end
  rise = (top - flood) / level.frames
  started = game.frame()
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

function on_death(p)
  if not flood then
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
  drain[p] = y - DRAIN * streak[p]
end

-- The line on player p's screen: the head start's seconds, then the flood's depth below the glove.
local function status(p)
  local left = started + grace() - game.frame()
  if not rising and left > 0 then
    game.show(p, name .. "   Rises in " .. (left + 19) // 20, 30)
    return
  end
  local x, y, z = game.pos(p)
  if y and not game.dying(p) then
    game.show(p, name .. "   " .. math.max(0, math.floor((y - flood) / METER)) .. " m below", 30)
  end
end

function on_frame()
  if not flood then
    return
  end
  if not rising and game.frame() - started > grace() then
    rising = true
  end
  if rising and flood < top then
    flood = flood + rise
    if flood > top then
      flood = top
    end
  end
  -- A glove that is back from its death drains the flood below its checkpoint.
  for p = 0, 15 do
    if drain[p] and (not game.has_player(p) or not game.dying(p)) then
      if game.has_player(p) and flood > drain[p] then
        flood = drain[p]
      end
      drain[p] = nil
    end
  end
  game.set_surface(level.kind, flood)
  local f = game.frame()
  for p = 0, 15 do
    if game.has_player(p) and not game.dying(p) then
      local x, y, z = game.pos(p)
      if y and y + DEEP < flood then
        game.kill(p)
      elseif f % 10 == 0 then
        status(p)
      end
    end
  end
end
