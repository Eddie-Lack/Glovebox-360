-- Basketball Sim: the basketball match in its sim style (game.hoops with style 1). Gloves with longer arms and legs
-- play four quarters with a shot clock, inbound passes, out of bounds, fouls and free throws, and no power-ups. The
-- game runs the match. This script reads the host's options, writes the board and the legend, and shows each event
-- for a short time. The winner stays on the board until the next game, and a break's label until the next period.
-- The legend shows for 10 seconds after a player joins, at a tip-off, in a break between periods, and while the
-- player holds L.

local LEVEL = 38
local EVENT_FRAMES = 2 * 20       -- how long an event stays on the board, in frames
local LEGEND_FRAMES = 10 * 20     -- how long the legend shows

local TEAM = { [0] = "RED", [1] = "BLUE" }

local here = {}
local lastKey                     -- the latest event seen, as its kind and frame
local eventText = ""
local eventUntil = 0
local legendOn = {}
local legendUntil = {}            -- the frame each player's legend goes away
local winText = ""
local breakText = ""              -- the break's label: it stays on the board until the next period

local function clock(frames)
  local s = (frames + 19) // 20
  return (s // 60) .. ":" .. string.format("%02d", s % 60)
end

-- The period: Q1 to Q4, then OT, OT2 and up.
local function period(q)
  if q <= 4 then return "Q" .. q end
  if q == 5 then return "OT" end
  return "OT" .. (q - 4)
end

-- Who did it: the player's name, or the team's name for a bot.
local function who(p, team)
  if p >= 0 then return "{" .. p .. "}" end
  return TEAM[team] or ""
end

local function event_text(kind, p, team, value)
  if kind == 1 then return who(p, team) .. " SCORES 2" end
  if kind == 2 then return who(p, team) .. " THREE" end
  if kind == 3 then return who(p, team) .. " DUNK" end
  if kind == 4 then return who(p, team) .. " BLOCK" end
  if kind == 5 then return who(p, team) .. " STEAL" end
  if kind == 8 then return "SHOT CLOCK" end
  if kind == 9 then return (TEAM[value] or "") .. " WINS" end
  if kind == 10 then return "OVERTIME" end
  if kind == 11 then return "TIP-OFF" end
  if kind == 12 then
    if value == 1 then return "AND ONE" end
    return who(p, team) .. " FOUL"
  end
  if kind == 13 then
    if value == 1 then return "" end
    return who(p, team) .. " MISSES"
  end
  if kind == 14 then return "OUT OF BOUNDS" end
  if kind == 15 then
    if value == 2 then return "HALFTIME" end
    return "END OF " .. period(value)
  end
  return ""
end

local function legend()
  game.legend(1, "[A]  PASS / STEAL")
  game.legend(2, "[B]  SHOOT / JUMP")
  game.legend(3, "[Z]  SPRINT")
  game.legend(4, "[R]  PROTECT / HANDS UP")
  game.legend(5, "[CD] [CU]  SWITCH")
  game.legend(6, "[CR]  FOUL")
end

function on_join(p)
  here[p] = true
  legendUntil[p] = game.frame() + LEGEND_FRAMES
end

function on_leave(p)
  here[p] = nil
  legendOn[p] = nil
  legendUntil[p] = nil
end

function on_frame()
  if game.level() ~= LEVEL then
    game.hoops(false)
    return
  end
  local minutes = game.option(0, "QUARTER LENGTH", 2, 1, 5, 1, "MIN")
  local size = game.option(1, "TEAM SIZE", 3, 1, 5, 1)
  local bots = game.option(2, "BOTS", 2, 1, 3, 1, "EASY|MEDIUM|HARD")
  local fouls = game.option(3, "FOULS", 1, 0, 1, 1, "OFF|ON")
  game.hoops(true, size, minutes, bots, false, 1, fouls == 1)

  local f = game.frame()
  local kind, p, team, value, at = game.hoops_event()
  local key = kind .. ":" .. at
  if kind ~= 0 and key ~= lastKey then
    lastKey = key
    local text = event_text(kind, p, team, value)
    if text ~= "" then
      eventText = text
      eventUntil = f + EVENT_FRAMES
    end
    if kind == 9 then winText = eventText end
    if kind == 10 or kind == 15 then breakText = text end
  end

  if f % 5 == 0 or f == eventUntil then
    local line = "RED " .. game.hoops_score(0) .. "   BLUE " .. game.hoops_score(1)
    local q = game.hoops_period()
    if q > 0 then line = line .. "   " .. period(q) .. " " .. clock(game.hoops_clock()) end
    local phase = game.hoops_phase()
    local shot = game.hoops_shot_clock()
    if phase == 2 or phase == 5 then
      line = line .. "   SHOT " .. (shot + 19) // 20
    end
    game.board(1, line)
    if phase == 4 then
      game.board(2, winText)
    elseif phase == 7 then
      game.board(2, breakText)
    else
      game.board(2, f < eventUntil and eventText or "")
    end
  end

  legend()
  for q = 0, 15 do
    -- The legend shows after a join, at a tip-off, in a break, and while the player holds L.
    local ph = game.hoops_phase()
    local again = ph == 1 or ph == 7 or ((game.buttons(q) or 0) & 0x0020) ~= 0
    local want = here[q] and (f < (legendUntil[q] or 0) or again) or false
    if want ~= (legendOn[q] or false) then
      legendOn[q] = want
      game.legend_show(q, want)
    end
  end
end
