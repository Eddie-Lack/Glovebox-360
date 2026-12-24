-- Prop Hunt: Hide and Seek where the hiders look like objects of the level. The seeker finds a hider by touching them.
--
-- A round starts with a hiding time (hide_frames()). The seeker's screen is black and the seeker can't move. Then the
-- seeker looks. A found hider seeks too (MODE "infection"), or watches the seeker who found them (MODE "classic").
-- The round ends when every hider is found, or when the seeking time (seek_frames()) runs out. A new round starts with
-- the next seeker. The first seeker comes from the session's seed. Then each player seeks in turn, by player number.
-- A shorter hiding or seeking time ends one that runs at once.
-- During a round the name tags and the player list's levels are hidden. The board shows who was found and when.
-- A player who comes in during a round hides. The game needs at least 2 players.
--
-- With PROPS true (the pack Prop Hunt) each hider looks like an object of the level, or one of the basic props every
-- level has. A hider walks with the stick or the D-pad. A rises and B lowers the prop (the game moves it), and with Z
-- held the stick and the C buttons turn it. R picks another object. L sets the prop in its place, and L again lets it
-- go. C-up calls out: the seekers near the prop hear it. The game gets no other button of a prop. A hider sees the
-- controls in the lower right corner. The seeker finds a hider by touching the prop. While a hider looks like an
-- object, the game keeps their glove out of play (game.disguise): nothing hurts it, nothing touches it, and it never
-- falls.

-- The pause menu has no Checkpoint: it would take a player away from the others at once.
game.pause_row("checkpoint", false)

-- Options. Times in frames, 20 a second.
local MODE = "infection"          -- "infection" or "classic"
local PROPS = true
local END_FRAMES = 8 * 20
local TOUCH = 35                  -- how near a seeker must come to a hider
local SET_BUTTON = 0x0020         -- L
local NEXT_BUTTON = 0x0010        -- R
local CALL_BUTTON = 0x0008        -- C-up
local TURN_BUTTON = 0x2000        -- Z: C-up turns the prop while it's held
local TAP_FRAMES = 6              -- a press of Z no longer than this, with no other button, sets too
local CALL_FRAMES = 40            -- the shortest time between two calls

-- Frames in the hiding time: the option HIDE TIME, 45 seconds unless the host sets it.
local function hide_frames()
  return game.option(0, "HIDE TIME", 45, 15, 120, 15, "S") * 20
end

-- Frames in the seeking time: the option SEEK TIME, 4 minutes unless the host sets it.
local function seek_frames()
  return game.option(1, "SEEK TIME", 4, 1, 10, 1, "MIN") * 1200
end

local phase = "wait"              -- "wait", "hide", "seek" or "end"
local phaseFrom = 0               -- the frame the phase began
local here = {}                   -- the players in this level
local role = {}                   -- "seeker", "hider" or "watcher", by player
local prop = {}                   -- each hider's prop
local settled = {}
local zFrames, zAlone = {}, {}
local lastButtons = {}
local lastCall = {}               -- the frame of each hider's last call
local lastSeeker                  -- the round's first seeker
local round = 0
local found = {}                  -- {player, frames into the seek}, in order
local waitShown = -1000

local function count_here()
  local n = 0
  for p = 0, 15 do
    if here[p] then n = n + 1 end
  end
  return n
end

local function clock(frames)
  local s = frames // 20
  return (s // 60) .. ":" .. string.format("%02d", s % 60)
end

-- Whether seeker a touches hider b: b's prop when b looks like one, else b's glove. A prop's touch reaches half again as
-- high: a seeker's double jump reaches a prop at its top height.
local function near(a, b)
  if game.dying(a) or game.dying(b) then return false end
  local ax, ay, az = game.pos(a)
  local bx, by, bz, tall
  if PROPS then bx, by, bz = game.prop_pos(b) end
  tall = bx and 1.5 or 1
  if not bx then bx, by, bz = game.pos(b) end
  if not ax or not bx then return false end
  local dx, dy, dz = ax - bx, (ay - by) / tall, az - bz
  return dx * dx + dy * dy + dz * dz < TOUCH * TOUCH
end

-- Everything this script set on a player goes back.
local function release(p)
  game.freeze(p, false)
  game.blind(p, false)
  game.watch(p)
  if PROPS then
    game.disguise(p)
    game.legend_show(p, false)
  end
  settled[p] = nil
  prop[p] = nil
end

local function any_seeker()
  for p = 0, 15 do
    if here[p] and role[p] == "seeker" then return p end
  end
  return nil
end

local function hiders_left()
  local n = 0
  for p = 0, 15 do
    if here[p] and role[p] == "hider" then n = n + 1 end
  end
  return n
end

local function board()
  local seekers = {}
  for p = 0, 15 do
    if here[p] and role[p] == "seeker" and #seekers < 3 then seekers[#seekers + 1] = "{" .. p .. "}" end
  end
  game.board(1, "ROUND " .. round .. "  SEEK " .. table.concat(seekers, " "))
  -- The 7 newest finds.
  local first = #found > 7 and #found - 7 or 0
  for i = 1, 7 do
    local f = found[first + i]
    if f then
      game.board(i + 1, "{" .. f[1] .. "} " .. clock(f[2]))
    else
      game.board(i + 1, "")
    end
  end
end

local function clear_board()
  for i = 1, 8 do game.board(i, "") end
end

local function disguise(p)
  local n = game.props()
  if n > 0 then
    prop[p] = (prop[p] or game.random(n) - 1) % n
    game.disguise(p, prop[p])
  end
end

local function become_hider(p)
  release(p)
  role[p] = "hider"
  if PROPS then
    disguise(p)
    game.legend(1, "[A]  RISE")
    game.legend(2, "[B]  LOWER")
    game.legend(3, "HOLD [Z]  TURN")
    game.legend(4, "[R]  NEXT PROP")
    game.legend(5, "[Z]  SET OR LET GO")
    game.legend(6, "[CU]  CALL OUT")
    game.legend_show(p, true)
  end
end

-- The next seeker: the session's seed picks the first, then the next player by number.
local function next_seeker()
  local list = {}
  for p = 0, 15 do
    if here[p] then list[#list + 1] = p end
  end
  if not lastSeeker then
    return list[game.seed() % #list + 1]
  end
  for i = 1, #list do
    if list[i] > lastSeeker then return list[i] end
  end
  return list[1]
end

local function start_round()
  if count_here() < 2 then
    phase = "wait"
    game.hide_names(false)
    clear_board()
    for p = 0, 15 do
      if here[p] then release(p) end
      role[p] = nil
    end
    return
  end
  round = round + 1
  found = {}
  lastSeeker = next_seeker()
  for p = 0, 15 do
    if here[p] then
      if p == lastSeeker then
        release(p)
        role[p] = "seeker"
        game.freeze(p, true)
        game.blind(p, true)
      else
        become_hider(p)
      end
    end
  end
  game.hide_names(true)
  phase = "hide"
  phaseFrom = game.frame()
  board()
end

local function end_round()
  phase = "end"
  phaseFrom = game.frame()
  game.hide_names(false)
  for p = 0, 15 do
    if here[p] then
      game.freeze(p, false)
      game.blind(p, false)
      if PROPS then
        game.disguise(p)
        game.legend_show(p, false)
      end
    end
  end
  board()
end

local function find(h, s)
  found[#found + 1] = {h, game.frame() - phaseFrom}
  if PROPS then
    game.disguise(h)
    game.legend_show(h, false)
  end
  settled[h] = nil
  if MODE == "classic" then
    role[h] = "watcher"
    game.freeze(h, true)
    game.watch(h, s)
  else
    role[h] = "seeker"
    game.freeze(h, false)
  end
  board()
end

function on_join(p)
  here[p] = true
  lastButtons[p] = 0
  if phase == "hide" or phase == "seek" then
    become_hider(p)
    board()
  end
end

function on_leave(p)
  here[p] = nil
  release(p)
  role[p] = nil
  -- Watchers of this player watch another seeker.
  local s = any_seeker()
  for q = 0, 15 do
    if here[q] and role[q] == "watcher" then
      if s then game.watch(q, s) else game.watch(q) end
    end
  end
  if phase == "hide" or phase == "seek" then board() end
end

-- A hider of Prop Hunt picks another object with NEXT_BUTTON, sets the prop or lets it go with SET_BUTTON or a short
-- press of TURN_BUTTON, and calls out with CALL_BUTTON.
local function prop_buttons(p)
  local b = game.buttons(p) or 0
  local pressed = b & ~(lastButtons[p] or 0)
  lastButtons[p] = b
  if role[p] ~= "hider" or game.props() == 0 then return end
  if pressed & NEXT_BUTTON ~= 0 and not settled[p] then
    prop[p] = (prop[p] or 0) + 1
    disguise(p)
  end
  local tapped = false
  if b & TURN_BUTTON ~= 0 then
    zAlone[p] = (zFrames[p] or 0) == 0 and b == TURN_BUTTON or zAlone[p] and b == TURN_BUTTON
    zFrames[p] = (zFrames[p] or 0) + 1
  else
    tapped = zAlone[p] == true and (zFrames[p] or 0) > 0 and zFrames[p] <= TAP_FRAMES
    zFrames[p], zAlone[p] = 0, nil
  end
  if pressed & SET_BUTTON ~= 0 or tapped then
    settled[p] = not settled[p] or nil
    game.freeze(p, settled[p] == true)
  end
  if pressed & CALL_BUTTON ~= 0 and b & TURN_BUTTON == 0 and game.frame() - (lastCall[p] or -1000) >= CALL_FRAMES then
    lastCall[p] = game.frame()
    game.call_out(p)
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
          if here[p] then game.show(p, "PROP HUNT: 2 PLAYERS", 60) end
        end
      end
      return
    end
  end
  if phase ~= "end" and count_here() < 2 then
    start_round()
    return
  end
  local t = f - phaseFrom
  if PROPS and (phase == "hide" or phase == "seek") then
    for p = 0, 15 do
      if here[p] then prop_buttons(p) end
    end
  end
  if phase == "hide" then
    local hide = hide_frames()
    local left = clock(math.max(hide - t, 0))
    for p = 0, 15 do
      if here[p] then
        if role[p] == "seeker" then
          game.show(p, "SEEKER  " .. left, 10)
        elseif settled[p] then
          game.show(p, "SETTLED  " .. left, 10)
        else
          game.show(p, "HIDE  " .. left, 10)
        end
      end
    end
    if t >= hide then
      phase = "seek"
      phaseFrom = f
      for p = 0, 15 do
        if here[p] and role[p] == "seeker" then
          game.freeze(p, false)
          game.blind(p, false)
        end
      end
    end
  elseif phase == "seek" then
    for s = 0, 15 do
      if here[s] and role[s] == "seeker" then
        for h = 0, 15 do
          if here[h] and role[h] == "hider" and near(s, h) then
            find(h, s)
          end
        end
      end
    end
    local seek = seek_frames()
    local left = clock(math.max(seek - t, 0))
    for p = 0, 15 do
      if here[p] then
        local what = role[p] == "seeker" and "SEEK" or role[p] == "watcher" and "FOUND" or settled[p] and "SETTLED"
          or "HIDE"
        game.show(p, what .. "  " .. left .. "  " .. hiders_left() .. " LEFT", 10)
      end
    end
    if t >= seek or hiders_left() == 0 or not any_seeker() then
      end_round()
    end
  elseif phase == "end" then
    for p = 0, 15 do
      if here[p] then
        game.show(p, hiders_left() == 0 and "ALL FOUND" or "TIME UP  " .. hiders_left() .. " HIDDEN", 10)
      end
    end
    if t >= END_FRAMES then
      start_round()
    end
  end
end
