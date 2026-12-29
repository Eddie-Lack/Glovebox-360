-- Prop Hunt: Hide and Seek where the hiders look like objects of the level. The seeker finds a hider by touching them.
--
-- A round starts with a hiding time (hide_frames()). The seeker's screen is black and the seeker can't move. Then the
-- seeker looks. A found hider seeks too (MODE "infection"), or watches the seeker who found them (MODE "classic").
-- The round ends when every hider is found, or when the seeking time (seek_frames()) runs out. A new round starts with
-- the next seeker. The first seeker comes from the session's seed. Then each player seeks in turn, by player number.
-- A shorter hiding or seeking time ends one that runs at once.
-- During a round the name tags and the player list's levels are hidden. The board shows who was found and when. A
-- seeker carries their ball, and it pulses red: everyone who sees a seeker knows it. A hider who isn't found gets a
-- point, and the first seeker gets one when all are found. The board shows the points after each round.
-- The level's exits are shut during a round: an exit takes everyone along and would end it.
-- A player who comes in during a round hides. When the seeker leaves during the hiding time, the next player by
-- number seeks. The game needs at least 2 players.
--
-- With PROPS true (the pack Prop Hunt) each hider looks like an object of the level, or one of the basic props every
-- level has. A hider walks with the stick or the D-pad. A rises and B lowers the prop (the game moves it), and with Z
-- held the stick and the C buttons turn it. R picks another object. L sets the prop in its place, and L again lets it
-- go. The camera's buttons still work for a set prop. C-up calls out: the seekers near the prop hear it. The game gets
-- no other button of a prop. A hider who isn't set sees the controls in the lower right corner. The seeker finds a
-- hider by touching the prop. While a hider looks like an object, the game keeps their glove out of play
-- (game.disguise): nothing hurts it, nothing touches it, and it never falls.

-- The pause menu has no Checkpoint: it would take a player away from the others at once.
game.pause_row("checkpoint", false)
-- Mr Tip's box would cover the screen.
game.tips(false)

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
local CAMERA_BUTTONS = 0x0007     -- C-left, C-right and C-down
local BALL_UP = 45                -- how high over a seeker's glove their ball is put: the glove catches it
local SEEKER_COLOR = 0xFF2020
local CALL_FRAMES = 40            -- the shortest time between two calls

-- Frames in the hiding time: the option HIDE TIME, 30 seconds unless the host sets it.
local function hide_frames()
  return game.option(0, "HIDE TIME", 30, 15, 120, 15, "S") * 20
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
local settled = {}                -- where each set prop's glove stands
local points = {}
local marked = {}                 -- the seekers whose balls pulse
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

-- A burst at player p's place, a hider's prop included.
local function effect(p, kind)
  local x, y, z
  if PROPS then x, y, z = game.prop_pos(p) end
  if not x then x, y, z = game.pos(p) end
  if x then game.effect(kind, x, y + 10, z) end
end

-- Each seeker's ball pulses red, and comes to their glove once they seek. A ball that the glove holds stays in it.
local function mark_seekers()
  for p = 0, 15 do
    local seeks = here[p] and role[p] == "seeker" and (phase == "hide" or phase == "seek")
    if seeks and not marked[p] then
      marked[p] = true
      game.tint_ball(p, SEEKER_COLOR)
    elseif not seeks and marked[p] then
      marked[p] = nil
      game.tint_ball(p)
    end
    if seeks and phase == "seek" and not game.dying(p) then
      local x, y, z = game.pos(p)
      if x then game.ball_place(p, x, y + BALL_UP, z) end
    end
  end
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

-- During a round: the first seeker, and the 7 newest finds. After it: the 7 players with the most points.
local function board()
  local lines = {}
  if phase == "end" then
    for p = 0, 15 do
      if here[p] then lines[#lines + 1] = p end
    end
    table.sort(lines, function(a, b)
      if (points[a] or 0) ~= (points[b] or 0) then return (points[a] or 0) > (points[b] or 0) end
      return a < b
    end)
    game.board(1, "ROUND " .. round .. "  POINTS")
  else
    game.board(1, "ROUND " .. round .. "  SEEK {" .. lastSeeker .. "}")
  end
  local first = #found > 7 and #found - 7 or 0
  for i = 1, 7 do
    local p, f = lines[i], found[first + i]
    if p then
      game.board(i + 1, "{" .. p .. "}  " .. (points[p] or 0))
    elseif f and phase ~= "end" then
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
    game.legend(1, "[A] [B]  RISE, LOWER")
    game.legend(2, "HOLD [Z]  TURN")
    game.legend(3, "[R]  NEXT PROP")
    game.legend(4, "[Z]  SET OR LET GO")
    game.legend(5, "[CU]  CALL OUT")
    -- An empty line under them: the last line's place touches the number of lives.
    game.legend(6, " ")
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
    game.lock_exit(false)
    clear_board()
    for p = 0, 15 do
      if here[p] then release(p) end
      role[p] = nil
    end
    mark_seekers()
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
  game.lock_exit(true)
  phase = "hide"
  phaseFrom = game.frame()
  board()
end

local function end_round()
  phase = "end"
  phaseFrom = game.frame()
  game.hide_names(false)
  game.lock_exit(false)
  local all = hiders_left() == 0
  for p = 0, 15 do
    if here[p] then
      local wins = role[p] == "hider" or all and p == lastSeeker
      if wins then points[p] = (points[p] or 0) + 1 end
      game.sound(p, wins and "good" or "bad")
    end
  end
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
  effect(h, "burst")
  for p = 0, 15 do
    if here[p] then game.sound(p, p == h and "bad" or p == s and "good" or "select") end
  end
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
  local sought = role[p] == "seeker"
  here[p] = nil
  release(p)
  role[p] = nil
  points[p] = nil
  if marked[p] then
    -- The next player in this place has a ball of its own color.
    game.tint_ball(p)
    marked[p] = nil
  end
  -- The seeker left during the hiding time: the next player by number seeks.
  if phase == "hide" and sought and not any_seeker() and count_here() >= 2 then
    lastSeeker = next_seeker()
    release(lastSeeker)
    role[lastSeeker] = "seeker"
    game.freeze(lastSeeker, true)
    game.blind(lastSeeker, true)
  end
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
    if settled[p] then
      settled[p] = nil
    else
      settled[p] = {game.pos(p)}
    end
    game.freeze(p, settled[p] ~= nil)
    game.legend_show(p, settled[p] == nil)
    game.sound(p, "select")
  elseif settled[p] then
    -- A frozen player's camera buttons do nothing. While only they are held, the prop isn't frozen, and it goes back
    -- to its place.
    local sx, sy = game.stick(p)
    local looks = b ~= 0 and b & ~CAMERA_BUTTONS == 0 and (sx or 0) == 0 and (sy or 0) == 0
    game.freeze(p, not looks)
    local at = settled[p]
    local x, _, z = game.pos(p)
    if x and at[1] and (x ~= at[1] or z ~= at[3]) then game.place(p, at[1], at[2], at[3]) end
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
        -- Players who are still on their way into the level count too.
        local n = 0
        for p = 0, 15 do
          if game.has_player(p) then n = n + 1 end
        end
        for p = 0, 15 do
          if here[p] and n < 2 then game.show(p, "PROP HUNT: 2 PLAYERS", 60) end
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
  mark_seekers()
  -- The last 5 seconds of the hiding time and of the seek tick.
  local rest = phase == "hide" and hide_frames() - t or phase == "seek" and seek_frames() - t or 0
  if rest > 0 and rest <= 100 and rest % 20 == 0 then game.sound(-1, "tick") end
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
      game.sound(-1, "checkpoint")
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

-- ---- The bots (game.bot): the Debug menu's Bots setting has the computer play every player.

local botAt, botStuck, botGoal, home = {}, {}, {}, nil

-- True when a glove can walk this way: ground ahead, neither far below nor far above.
local function open_way(x, y, z, dx, dz)
  for d = 40, 80, 40 do
    local g = game.ground(x + dx * d, y + 60, z + dz * d)
    if not g or g < y - 70 then return false end
  end
  return true
end

-- Bot p walks toward x, z, around drops. A bot that gets stuck goes sideways and jumps for a moment.
local function bot_go(p, x, z, buttons)
  local f = game.frame()
  local ax, ay, az = game.pos(p)
  if not ax then return end
  local far = math.sqrt((x - ax) ^ 2 + (z - az) ^ 2) + 0.01
  local dx, dz, turn = (x - ax) / far, (z - az) / far, 0
  if (f + p) % 10 == 0 then
    local was = botAt[p]
    if was and (ax - was[1]) ^ 2 + (az - was[2]) ^ 2 < 100 and far > 30 then
      botStuck[p] = {f + 20, (f // 40 + p) % 2 == 0 and 1.4 or -1.4}
    end
    botAt[p] = {ax, az}
  end
  local s = botStuck[p]
  if s and f < s[1] then
    turn = s[2]
    if f % 14 < 6 then buttons = 0x8000 end
  end
  for i = 0, 6 do
    local a = turn + (i + 1) // 2 * (i % 2 == 0 and 0.6 or -0.6)
    local wx, wz = dx * math.cos(a) - dz * math.sin(a), dx * math.sin(a) + dz * math.cos(a)
    local open = open_way(ax, ay, az, wx, wz)
    if i == 0 or open then game.walk(p, ax + wx * 100, az + wz * 100, buttons or 0) end
    if open then break end
  end
end

-- A place around the level's start to walk to, a new one every few seconds.
local function bot_roam(p, r)
  local f = game.frame()
  local g = botGoal[p]
  if not g or f > g[3] then
    g = {home[1] + game.random(2 * r) - r, home[2] + game.random(2 * r) - r, f + 60 + game.random(80)}
    botGoal[p] = g
  end
  return g[1], g[2]
end

-- The nearest player to p that ok(q) allows, and how far away.
local function bot_nearest(p, ok)
  local best, far
  local x, y, z = game.pos(p)
  for q = 0, 15 do
    local a, b, c = game.pos(q)
    if q ~= p and a and x and ok(q) then
      local d = math.sqrt((a - x) ^ 2 + 4 * (b - y) ^ 2 + (c - z) ^ 2)
      if not far or d < far then best, far = q, d end
    end
  end
  return best, far
end

-- Bot p runs from player q, and back toward the start when it's far from there.
local function bot_flee(p, q, r)
  local x, _, z = game.pos(p)
  local a, _, c = game.pos(q)
  local d = math.sqrt((x - a) ^ 2 + (z - c) ^ 2) + 1
  local gx, gz = bot_roam(p, r)
  bot_go(p, x + (x - a) / d * 200 + (gx - x) * 0.4, z + (z - c) / d * 200 + (gz - z) * 0.4,
    game.frame() % 40 < 5 and 0x8000 or 0)
end

local botSpot, botRound = {}, {}

-- A seeker sees a glove from afar, a prop only from near by, or after it called out.
local function bot_notices(p, q)
  local x, y, z = game.pos(p)
  local a, b, c = game.pos(q)
  local d = math.sqrt((a - x) ^ 2 + (b - y) ^ 2 + (c - z) ^ 2)
  local called = game.frame() - (lastCall[q] or -1000) < 100
  return d < (PROPS and not called and 150 or 600) and game.sees(x, y + 20, z, a, b + 20, c)
end

local function bot_hide(p, t)
  if botRound[p] ~= round then
    -- A new round: a new spot.
    botRound[p] = round
    botSpot[p] = {home[1] + game.random(1400) - 700, home[2] + game.random(1400) - 700}
  end
  local late = hide_frames() - t
  if settled[p] and phase == "hide" and late > 40 then
    game.press(p, t % 4 < 2 and SET_BUTTON or 0)
  elseif PROPS and phase == "hide" and t > 20 and t < 20 + p * 20 and t % 20 < 2 then
    game.press(p, NEXT_BUTTON)
  elseif phase == "hide" and late > 40 then
    bot_go(p, botSpot[p][1], botSpot[p][2])
  elseif PROPS then
    local call = phase == "seek" and (t + p * 97) % 500 < 2
    game.press(p, not settled[p] and t % 4 < 2 and SET_BUTTON or call and CALL_BUTTON or 0)
  else
    local s, d = bot_nearest(p, function(q) return role[q] == "seeker" end)
    if phase == "seek" and s and d < 250 then bot_flee(p, s, 700) else game.press(p, 0) end
  end
end

-- Each hider's way from the start: a place for every second of the hiding time. A seeker with nobody in sight walks
-- one hider's way from the place nearest to it, looks around where the way ends, and takes another hider's way after
-- a while. A level's walls have doors, and a way leads through them.
local way, wayRound, botWay = {}, 0, {}

local function bot_ways(f)
  if wayRound ~= round then
    way, wayRound, botWay = {}, round, {}
  end
  if phase == "hide" and f % 20 == 0 then
    for p = 0, 15 do
      local x, _, z = game.pos(p)
      if here[p] and role[p] == "hider" and x then
        way[p] = way[p] or {}
        way[p][#way[p] + 1] = {x, z}
      end
    end
  end
end

local function bot_search(p)
  local f, w = game.frame(), botWay[p]
  local x, _, z = game.pos(p)
  if not w or f > w.till or role[w.who] ~= "hider" then
    local left = {}
    for q = 0, 15 do
      if here[q] and role[q] == "hider" and way[q] then left[#left + 1] = q end
    end
    if #left == 0 then
      bot_go(p, bot_roam(p, 800))
      return
    end
    w = {who = left[game.random(#left)], at = 1, till = f + 500 + game.random(300), look = 0}
    local best
    for i = 1, #way[w.who] do
      local d = (way[w.who][i][1] - x) ^ 2 + (way[w.who][i][2] - z) ^ 2
      if not best or d < best then best, w.at = d, i end
    end
    botWay[p] = w
  end
  local places = way[w.who]
  while w.at < #places and (places[w.at][1] - x) ^ 2 + (places[w.at][2] - z) ^ 2 < 3600 do
    w.at = w.at + 1
  end
  local g = places[w.at]
  if w.at < #places or (g[1] - x) ^ 2 + (g[2] - z) ^ 2 > 3600 and w.look == 0 then
    bot_go(p, g[1], g[2])
    return
  end
  if f > w.look then
    w.look, w.x, w.z = f + 60 + game.random(60), g[1] + game.random(600) - 300, g[2] + game.random(600) - 300
  end
  bot_go(p, w.x, w.z)
end

local function bots()
  local f = game.frame()
  bot_ways(f)
  for p = 0, 15 do
    if here[p] and game.bot(p) and not game.dying(p) then
      if not home then
        local x, _, z = game.pos(p)
        home = {x, z}
      end
      if role[p] == "seeker" and phase == "seek" then
        local q, d = bot_nearest(p, function(q) return role[q] == "hider" and bot_notices(p, q) end)
        if q then
          local x, _, z = game.pos(q)
          bot_go(p, x, z, d < 90 and f % 16 < 5 and 0x8000 or 0)
        else
          bot_search(p)
        end
      elseif role[p] == "hider" then
        bot_hide(p, f - phaseFrom)
      else
        game.press(p, 0)
      end
    end
  end
end

do
  local rules = on_frame
  function on_frame()
    rules()
    bots()
  end
end
