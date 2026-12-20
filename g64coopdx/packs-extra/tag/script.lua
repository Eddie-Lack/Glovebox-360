-- Tag: one player is "it". Touching another player passes it on. The player who is it longest in a round loses.
--
-- A round lasts the round time (round_frames()). The board shows each player's time as it, and IT marks who is it
-- now. The ball of the player who is it pulses red, with IT over it. The player who passed it can't get it back for IMMUNE_FRAMES. The first player to be it comes from the
-- session's seed. Each new round starts with the next player by number. A player who comes in during a round starts
-- with no time. If the player who is it leaves, the next player by number is it. The game needs at least 2 players.

-- The pause menu has no Checkpoint: it would take a player away from the others at once.
game.pause_row("checkpoint", false)

-- Frames in a round: the option ROUND TIME, 3 minutes unless the host sets it. A shorter round time can end a round
-- that runs at once.
local function round_frames()
  return game.option(0, "ROUND TIME", 3, 1, 10, 1, "MIN") * 1200
end

-- Times in frames, 20 a second.
local IMMUNE_FRAMES = 2 * 20
local END_FRAMES = 8 * 20
local TOUCH = 35                  -- how near "it" must come to another player

local phase = "wait"              -- "wait", "play" or "end"
local phaseFrom = 0
local here = {}
local itTime = {}                 -- frames as it in this round, by player
local it                          -- the player who is it
local passedBy                    -- the player who passed it last, and is safe until safeUntil
local safeUntil = 0
local firstIt                     -- the player who was it first in the round
local loser
local round = 0
local waitShown = -1000
local marked                      -- the player whose ball shows that they are it
local IT_COLOR = 0xFF2020

local function count_here()
  local n = 0
  for p = 0, 15 do
    if here[p] then n = n + 1 end
  end
  return n
end

-- The ball of the player who is it pulses red; nobody's when p is nil.
local function mark(p)
  if marked == p then return end
  if marked and here[marked] then game.tint_ball(marked) end
  marked = p
  if p then game.tint_ball(p, IT_COLOR) end
end

local function clock(frames)
  local s = frames // 20
  return (s // 60) .. ":" .. string.format("%02d", s % 60)
end

local function near(a, b)
  if game.dying(a) or game.dying(b) then return false end
  local ax, ay, az = game.pos(a)
  local bx, by, bz = game.pos(b)
  if not ax or not bx then return false end
  local dx, dy, dz = ax - bx, ay - by, az - bz
  return dx * dx + dy * dy + dz * dz < TOUCH * TOUCH
end

-- The next player by number after p, or the session's seed's pick when p is nil.
local function next_player(p)
  local list = {}
  for q = 0, 15 do
    if here[q] then list[#list + 1] = q end
  end
  if #list == 0 then return nil end
  if not p then return list[game.seed() % #list + 1] end
  for i = 1, #list do
    if list[i] > p then return list[i] end
  end
  return list[1]
end

-- The board: the players by their time as it, longest first. 7 fit.
local function board()
  local list = {}
  for p = 0, 15 do
    if here[p] then list[#list + 1] = p end
  end
  table.sort(list, function(a, b)
    if (itTime[a] or 0) ~= (itTime[b] or 0) then return (itTime[a] or 0) > (itTime[b] or 0) end
    return a < b
  end)
  local left = phase == "play" and math.max(round_frames() - (game.frame() - phaseFrom), 0) or 0
  game.board(1, "TAG  ROUND " .. round .. "  " .. clock(left))
  for i = 1, 7 do
    local p = list[i]
    if p then
      local mark = p == it and phase == "play" and "IT " or p == loser and phase == "end" and "X  " or "   "
      game.board(i + 1, mark .. "{" .. p .. "} " .. clock(itTime[p] or 0))
    else
      game.board(i + 1, "")
    end
  end
end

local function clear_board()
  for i = 1, 8 do game.board(i, "") end
end

local function start_round()
  if count_here() < 2 then
    phase = "wait"
    mark(nil)
    it = nil
    clear_board()
    return
  end
  round = round + 1
  itTime = {}
  firstIt = next_player(firstIt)
  it = firstIt
  passedBy = nil
  loser = nil
  phase = "play"
  phaseFrom = game.frame()
  board()
end

local function end_round()
  phase = "end"
  phaseFrom = game.frame()
  loser = nil
  for p = 0, 15 do
    if here[p] and (loser == nil or (itTime[p] or 0) > (itTime[loser] or 0)) then loser = p end
  end
  board()
end

function on_join(p)
  here[p] = true
  itTime[p] = itTime[p] or 0
end

function on_leave(p)
  here[p] = nil
  itTime[p] = nil
  if p == passedBy then passedBy = nil end
  if p == marked then marked = nil end
  if p == it and phase == "play" then
    it = next_player(p)
  end
end

function on_frame()
  local f = game.frame()
  if phase == "wait" then
    if count_here() >= 2 then
      start_round()
    else
      if f - waitShown >= 40 then
        waitShown = f
        for p = 0, 15 do
          if here[p] then game.show(p, "TAG: 2 PLAYERS", 60) end
        end
      end
      return
    end
  end
  if phase == "play" and count_here() < 2 then
    start_round()
    return
  end
  local t = f - phaseFrom
  if phase == "play" and t >= round_frames() then
    end_round()
  elseif phase == "play" then
    itTime[it] = (itTime[it] or 0) + 1
    mark(it)
    game.ball_text(it, "IT", 2)
    for q = 0, 15 do
      if here[q] and q ~= it and not (q == passedBy and f < safeUntil) and near(it, q) then
        passedBy = it
        safeUntil = f + IMMUNE_FRAMES
        it = q
        break
      end
    end
    for p = 0, 15 do
      if here[p] then
        if p == it then
          game.show(p, "YOU ARE IT", 10)
        elseif p == passedBy and f < safeUntil then
          game.show(p, "SAFE", 10)
        else
          game.show(p, "")
        end
      end
    end
    if f % 10 == 0 then board() end
  elseif phase == "end" then
    mark(nil)
    for p = 0, 15 do
      if here[p] then game.show(p, p == loser and "YOU LOSE" or "ROUND OVER", 10) end
    end
    if t >= END_FRAMES then
      start_round()
    end
  end
end
