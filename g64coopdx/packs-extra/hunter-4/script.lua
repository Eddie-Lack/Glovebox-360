-- Hunter: a dark glove with red eyes chases the nearest player. Its touch catches.
--
-- The hunter comes out where the first glove that moved AWAY came into play: the level's start or a checkpoint. It
-- comes out once every glove is away, or WAIT frames after the first one. For GRACE frames its touch catches nobody.
-- It chases the nearest player who is still in play.
-- Alone, a catch starts the level again. With others, a caught player is out: their glove is gray and stands still
-- until the round ends. The round ends when everyone is caught: everyone starts the level again, and the hunter comes
-- out again. Take every garib of the level: the hunter goes away, and the level's exit opens.
-- The screen shows how long you have lived since the hunter came out.
--
-- The packs Hunter 1 to Hunter 6 and Horror have this same script. Only the two lines below differ.
local DIFFICULTY = 4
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
local AWAY = 200    -- how far a glove moves from where it came into play before it counts as away
local WAIT = 300    -- frames after the first glove is away before the hunter comes out, if not all are away sooner
local GRACE = 40    -- frames after the hunter comes out in which its touch catches nobody
local SETTLE = 20   -- frames after a new start before a glove's place counts

local NAME = HORROR and "Horror" or ("Hunter " .. DIFFICULTY)
local on = LEVELS[game.level()] ~= nil

local phase = "wait"  -- "wait": the hunter isn't out; "hunt"; "done": every garib taken
local from = {}       -- where each player came into play, while the hunter waits
local firstAway       -- the frame the first glove was away, and where it came into play
local settle = {}     -- the frame from which a player's place counts
local restart = {}    -- true for a player who must start the level again
local caughtAt = {}   -- how long a caught player lived, in frames
local roundStart = 0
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

local function start_hunt(place)
  game.hunter(0, DIFFICULTY, place[1], place[2], place[3])
  phase = "hunt"
  roundStart = game.frame()
  from = {}
  firstAway = nil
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
  from = {}
  firstAway = nil
end

local function catch(p)
  caughtAt[p] = game.frame() - roundStart
  local others = 0
  for q = 0, 15 do
    if q ~= p and in_play(q) then
      others = others + 1
    end
  end
  if others == 0 then
    end_round()
  else
    game.set_out(p, true)
  end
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
  elseif phase == "hunt" and caughtAt[p] then
    game.show(p, NAME .. "   Caught " .. clock(caughtAt[p]), 40)
  elseif phase == "hunt" then
    game.show(p, NAME .. "   " .. clock(f - roundStart), 40)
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
  from[p] = nil
  settle[p] = 0
end

function on_leave(p)
  if not on then
    return
  end
  game.set_out(p, false)
  from[p] = nil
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
    local here, away = 0, 0
    for p = 0, 15 do
      if game.has_player(p) then
        here = here + 1
        if not game.dying(p) and not restart[p] and f >= (settle[p] or 0) then
          local x, y, z = game.pos(p)
          if not from[p] then
            from[p] = {x, y, z}
          end
          local dx, dy, dz = x - from[p][1], y - from[p][2], z - from[p][3]
          if dx * dx + dy * dy + dz * dz > AWAY * AWAY then
            away = away + 1
            if not firstAway then
              firstAway = {f, from[p]}
            end
          end
        end
      end
    end
    if firstAway and (away == here or f - firstAway[1] >= WAIT) then
      start_hunt(firstAway[2])
    end
  elseif phase == "hunt" then
    local p = f - roundStart >= GRACE and game.hunter_touch(0)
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
        end_round()
      end
    end
  end
  if f % 20 == 0 then
    for p = 0, 15 do
      if game.has_player(p) then
        status(p)
      end
    end
  end
end
