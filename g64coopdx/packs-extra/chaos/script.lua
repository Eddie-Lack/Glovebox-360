-- Chaos: every 30 seconds a new random effect changes the game. Its name shows on the screen while it lasts.
--
-- The first effect starts after GRACE frames. Each lasts the effect time (every()), until the next one. Some last
-- less, by their `frames`: First Person and Glove Cam SHORT frames, and the hardest ones on the controls and the
-- view HARD frames. An effect never lasts longer than the effect time.
--
-- The effect of each turn comes from the session's seed (game.seed), the level and the turn's number: every machine
-- picks the same, and another session gets other effects. The same effect never comes twice in a row. An effect with
-- `boss = false` doesn't come in a boss level, and one with `solo = false` doesn't come to a player alone: the next
-- one in the table comes in its place.
--
-- An effect has `set(on)`, called when it starts and when it ends, and may have `tick(f, left)`, called every frame
-- while it lasts. An effect that happens at once (a heal, a jump to another place) has `once()` instead: it happens
-- at the start and again every AGAIN frames while the effect lasts, and its name shows for ONCE frames each time.
-- Everything an effect changes goes back at its end. The table `EFFECTS` lists them all; the guide
-- (docs/guide/Extra-game-modes.md, "Chaos") has a line for each.
--
-- A small or a large level isn't an effect: the map scaler can only change the scale when the level starts again.
-- No effect locks the exits.

local GRACE = 200   -- frames before the first effect, 20 a second
local SHORT = 300   -- frames that First Person and Glove Cam last: 15 seconds
local HARD = 200    -- frames that the hardest effects last: 10 seconds
local AGAIN = 200   -- frames between two times of an effect that happens at once: 10 seconds
local ONCE = 60     -- frames that its name shows each time: 3 seconds

-- Frames between two effects: the option EFFECT TIME, 30 seconds unless the host sets it. A change counts from the
-- next effect on.
local function every()
  return game.option(0, "EFFECT TIME", 30, 5, 120, 5, "S") * 20
end

local MASK = 0xFFFFFFFF

-- A whole number of 32 bits from three others: the same on every machine.
local function mix(a, b, c)
  local h = (a ~ (b * 0x9E3779B1) ~ (c * 0x85EBCA77)) & MASK
  h = ((h ~ (h >> 16)) * 0x7FEB352D) & MASK
  h = ((h ~ (h >> 15)) * 0x846CA68B) & MASK
  return h ~ (h >> 16)
end

local BOSS = {[13] = true, [18] = true, [23] = true, [28] = true, [33] = true, [38] = true, [39] = true, [40] = true}

local turn = -1      -- the turn of the effect that is on

-- ---- Helpers for the effects

-- Calls fn(p) for every player in the level.
local function each(fn)
  for p = 0, 15 do
    if game.has_player(p) then
      fn(p)
    end
  end
end

-- Calls fn(p) for every player in the level whose glove plays: not dying.
local function each_alive(fn)
  for p = 0, 15 do
    if game.has_player(p) and not game.dying(p) then
      fn(p)
    end
  end
end

local function players()
  local n = 0
  each(function() n = n + 1 end)
  return n
end

local function clamp(v, lo, hi)
  if v < lo then return lo end
  if v > hi then return hi end
  return v
end

-- A push of player p toward a place, at most `most` on each side, nothing nearer than `near`.
local function pull(p, x, z, k, most, near)
  local gx, _, gz = game.pos(p)
  local dx, dz = x - gx, z - gz
  if dx * dx + dz * dz < near * near then
    return
  end
  game.push(p, clamp(dx * k, -most, most), 0, clamp(dz * k, -most, most))
end

-- The middle of every glove but player p's, or nil when p is alone.
local function middle_of_others(p)
  local x, z, n = 0, 0, 0
  each_alive(function(q)
    if q ~= p then
      local qx, _, qz = game.pos(q)
      x, z, n = x + qx, z + qz, n + 1
    end
  end)
  if n == 0 then
    return nil
  end
  return x / n, z / n
end

-- A color of a wheel of 768 steps: red, green, blue and back.
local function hue(h)
  h = h % 768
  local f = h % 256
  if h < 256 then
    return ((255 - f) << 16) | (f << 8)
  elseif h < 512 then
    return ((255 - f) << 8) | f
  end
  return (f << 16) | (255 - f)
end

-- Where each glove stood on the ground, every 20 frames: the last 6 places. Rewind takes a glove back to the oldest.
local trail = {}
local function keep_trail(f)
  if f % 20 ~= 0 then
    return
  end
  each_alive(function(p)
    if game.on_ground(p) then
      local t = trail[p] or {}
      local x, y, z = game.pos(p)
      table.insert(t, {x, y, z})
      if #t > 6 then
        table.remove(t, 1)
      end
      trail[p] = t
    end
  end)
end

-- Effects that set one value for everyone and give it back at their end.
local function gravity(pct)
  return function(on) game.gravity(on and pct or 100) end
end
local function moves(speed, jump, ball)
  return function(on)
    if on then game.move_scale(speed, jump, ball) else game.move_scale() end
  end
end
local function input(kind)
  return function(on) game.input(on and kind or "none") end
end
local function view(kind, color)
  return function(on)
    if not on then
      game.view("none")
    elseif color then
      game.view(kind, color)
    else
      game.view(kind)
    end
  end
end
local function enemies(kind)
  return function(on) game.enemy_speed(on and kind or "normal") end
end
local function cheat(kind)
  return function(on) game.cheat_effect(kind, on) end
end
-- The cheat is asked for again every half second: the game may refuse it at first (a glove in the level's opening).
local function cheat_again(kind)
  return function(f) if f % 10 == 0 then game.cheat_effect(kind, true) end end
end
local function forms(mask)
  return function(on) if on then game.ball_forms(mask) else game.ball_forms() end end
end

-- A spell for every glove: given again every half second to a glove without it (a late player, a glove after a death),
-- for the frames left, and ended at the effect's end.
local function spell(kind)
  return {
    set = function(on)
      if not on then
        each(function(p) game.spell(p, kind, 0) end)
      end
    end,
    tick = function(f, left)
      if left % 10 == 0 then
        each(function(p) game.spell(p, kind, left) end)
      end
    end,
  }
end

local function with(t, name, extra)
  t.name = name
  for k, v in pairs(extra or {}) do
    t[k] = v
  end
  return t
end

-- Health each glove had when Glass Glove started.
local glass = {}
-- Frames each glove has stood on the ground, for Floor Is Lava.
local standing = {}
-- The pick-ups that Potion Party gave each player.
local potions = {}
local POTIONS = {4, 5, 0, 3}

local EFFECTS = {
  -- The first six, as the mode had them.
  {name = "Low Gravity", set = function(on) game.low_gravity(on) end},
  {name = "Reversed Stick", set = function(on) game.reverse_stick(on) end},
  {name = "First Person", frames = SHORT, set = function(on) game.first_person(on and "always" or "off") end},
  {name = "Fast Enemies", set = function(on) game.fast_enemies(on) end},
  {name = "Slippery Floor", set = function(on) game.slippery(on) end},
  {name = "Big Glove", set = function() end,
   tick = function(f, left) if left % 10 == 0 then each(function(p) game.big_glove(p, left) end) end end},

  -- Gravity and moves.
  {name = "Moon Gravity", set = gravity(25)},
  {name = "Heavy Gravity", set = gravity(200)},
  {name = "Super Speed", set = moves(200, 100, 100)},
  {name = "Slow Glove", set = moves(50, 100, 100)},
  {name = "Mega Jump", set = moves(100, 200, 100)},
  {name = "Tiny Jump", set = moves(100, 50, 100)},
  {name = "Mega Throw", set = moves(100, 100, 200)},

  -- Pushes.
  {name = "Moon Jump", set = function() end, tick = function()
    each_alive(function(p)
      if (game.buttons(p) or 0) & 0x8000 ~= 0 then game.push(p, 0, 2.2, 0) end
    end)
  end},
  {name = "Wind", set = function() end, tick = function()
    local a = (mix(game.seed(), game.level(), turn) % 8) * 0.785398
    local wx, wz = 0.5 * math.cos(a), 0.5 * math.sin(a)
    each_alive(function(p) game.push(p, wx, 0, wz) end)
  end},
  {name = "Hurricane", set = function() end, tick = function(f)
    local a = f * 0.03
    local wx, wz = 0.9 * math.cos(a), 0.9 * math.sin(a)
    each_alive(function(p) game.push(p, wx, 0, wz) end)
  end},
  {name = "Bouncy Floor", set = function() end, tick = function()
    each_alive(function(p) if game.on_ground(p) then game.push(p, 0, 12, 0) end end)
  end},
  {name = "Launch", once = function() each_alive(function(p) game.push(p, 0, 25, 0) end) end},
  {name = "Magnet", set = function() end, tick = function()
    each_alive(function(p)
      local x, z = middle_of_others(p)
      if not x then
        local bx, _, bz = game.ball_pos(p)
        x, z = bx, bz
      end
      if x then pull(p, x, z, 0.004, 0.6, 30) end
    end)
  end},
  {name = "Repel", set = function() end, tick = function()
    each_alive(function(p)
      local x, z = middle_of_others(p)
      if not x then
        local bx, _, bz = game.ball_pos(p)
        x, z = bx, bz
      end
      if x then
        local gx, _, gz = game.pos(p)
        pull(p, 2 * gx - x, 2 * gz - z, 0.004, 0.6, 0)
      end
    end)
  end},
  {name = "Exit Magnet", set = function() end, tick = function()
    local x, _, z = game.exit_pos()
    if x then each_alive(function(p) pull(p, x, z, 0.003, 0.5, 40) end) end
  end},

  -- Jumps to another place: at the start, and again every AGAIN frames.
  {name = "Rewind", once = function()
    each_alive(function(p)
      local t = trail[p]
      if t and #t > 0 then game.place(p, t[1][1], t[1][2], t[1][3]) end
    end)
  end},
  {name = "Swap Places", solo = false, once = function()
    local list, at = {}, {}
    each_alive(function(p) table.insert(list, p) end)
    for i, p in ipairs(list) do at[i] = {game.pos(p)} end
    for i, p in ipairs(list) do
      local w = at[i % #list + 1]
      game.place(p, w[1], w[2], w[3])
    end
  end},
  {name = "Huddle", solo = false, once = function()
    local list = {}
    each_alive(function(p) table.insert(list, p) end)
    if #list < 2 then return end
    local x, y, z = game.pos(list[mix(game.seed(), game.level(), turn) % #list + 1])
    for i, p in ipairs(list) do game.place(p, x + (i - 1) * 8, y, z) end
  end},
  {name = "Back to Checkpoint", once = function()
    each_alive(function(p)
      local x, y, z = game.checkpoint(p)
      if x then game.place(p, x, y, z) end
    end)
  end},

  -- The controls.
  {name = "A-B Swap", set = input("swap_ab")},
  {name = "B-Z Swap", set = input("swap_bz")},
  {name = "Left Is Right", set = input("invert_x")},
  {name = "Up Is Down", set = input("invert_y")},
  {name = "Sideways Stick", set = input("sideways")},
  {name = "Stick Drift", set = input("drift")},
  {name = "Input Lag", frames = HARD, set = input("lag")},
  {name = "Ghost Buttons", frames = HARD, set = input("ghost")},
  {name = "No Jumping", set = input("no_a")},
  {name = "No Slaps", set = input("no_b")},
  {name = "Hiccups", set = input("hiccups")},
  {name = "Tiptoes", set = input("tiptoe")},
  {name = "Hair Trigger", set = input("full")},
  {name = "D-Pad Only", set = input("dpad")},
  {name = "Camera Locked", set = input("no_c")},
  {name = "Spinning Stick", set = input("spin")},
  {name = "Can't Stop", set = input("auto_run")},
  {name = "Sticky Buttons", set = input("sticky")},
  {name = "Button Shuffle", set = input("shuffle")},
  {name = "Stutter", frames = HARD, set = input("stutter")},
  {name = "Bunny Hop", set = input("bunny")},
  {name = "Red Light", frames = HARD, set = input("red_light"),
   text = function() return game.red_light() and "Red Light" or "Green Light" end},

  -- The view: each machine draws its own player's view this way.
  {name = "Mirror World", set = view("mirror")},
  {name = "Upside Down", set = view("upside_down")},
  {name = "Barrel Roll", set = view("roll")},
  {name = "Tilted View", set = view("tilt")},
  {name = "Zoom In", set = view("zoom")},
  {name = "Far Camera", set = view("far")},
  {name = "Close Camera", set = view("close")},
  {name = "Bird's Eye", set = view("bird")},
  {name = "Worm's Eye", set = view("worm")},
  {name = "Spinning Camera", set = view("spin")},
  {name = "Earthquake", set = view("shake")},
  {name = "Seasick", set = view("sway")},
  {name = "Red Alert", set = view("tint", 0xFF2020)},
  {name = "Night Time", set = view("tint", 0x101850)},
  {name = "Toxic Air", set = view("tint", 0x40FF40)},
  {name = "No HUD", set = view("no_hud")},
  {name = "Sleepy Eyes", set = view("sleepy")},
  {name = "Lights Out", frames = HARD, set = view("lights_out")},

  -- How gloves, balls and enemies are drawn.
  {name = "Tiny Gloves", set = view("tiny_gloves")},
  {name = "Huge Gloves", set = view("huge_gloves")},
  {name = "Flat Gloves", set = view("flat_gloves")},
  {name = "Long Gloves", set = view("long_gloves")},
  {name = "Tiny Balls", set = view("tiny_balls")},
  {name = "Invisible Gloves", set = view("no_gloves")},
  {name = "Giant Enemies", set = view("giant_enemies")},
  {name = "Tiny Enemies", set = view("tiny_enemies")},
  {name = "Invisible Enemies", set = view("no_enemies")},
  {name = "Rainbow Gloves", set = view("rainbow")},
  {name = "Wobbly Gloves", set = view("wobbly")},

  -- Enemies.
  {name = "Frozen Enemies", set = enemies("frozen")},
  {name = "Slow Enemies", set = enemies("slow")},
  {name = "Hyper Enemies", set = enemies("hyper")},

  -- Health.
  {name = "Invincible", set = function(on) game.no_hurt(on) end},
  {name = "Glass Glove", set = function(on)
    if on then
      glass = {}
      each(function(p) glass[p] = game.health(p) end)
    else
      each_alive(function(p)
        local h = glass[p] or 3
        if h > 0 and game.health(p) == 1 then game.set_health(p, h) end
      end)
    end
  end, tick = function(f)
    if f % 10 == 0 then
      each_alive(function(p)
        if (game.health(p) or 0) > 1 then
          if not glass[p] then glass[p] = game.health(p) end
          game.set_health(p, 1)
        end
      end)
    end
  end},
  {name = "Full Heal", once = function() each_alive(function(p) game.set_health(p, 3) end) end},
  {name = "Poison", set = function() end, tick = function(f, left)
    if left % 120 == 60 then
      each_alive(function(p) if (game.health(p) or 0) > 1 then game.hurt(p) end end)
    end
  end},
  {name = "Extra Life", once = function() each(function(p) game.add_life(p) end) end},
  {name = "Floor Is Lava", set = function() standing = {} end, tick = function()
    each_alive(function(p)
      if game.on_ground(p) then
        standing[p] = (standing[p] or 0) + 1
        if standing[p] >= 40 then
          standing[p] = 0
          if (game.health(p) or 0) > 1 then game.hurt(p) end
        end
      else
        standing[p] = 0
      end
    end)
  end},

  -- The game's spells.
  with(spell("frog"), "Frog Spell", {boss = false}),
  with(spell("speed"), "Speed Spell"),
  with(spell("boomerang"), "Boomerang Ball"),
  with(spell("vanish"), "Vanish Ball"),

  -- The game's cheats.
  {name = "Big Ball", set = cheat("big_ball"), tick = cheat_again("big_ball")},
  {name = "Fish Eye", set = cheat("fish_eye"), tick = cheat_again("fish_eye")},
  {name = "Mad Garibs", set = cheat("mad_garibs"), tick = cheat_again("mad_garibs")},

  -- Balls.
  {name = "Rubber Ball", set = forms(1)},
  {name = "Bowling Ball", set = forms(2)},
  {name = "Ball Bearing", set = forms(8)},
  {name = "Crystal Ball", set = forms(64)},
  {name = "Power Ball", set = function(on) game.power_ball(on) end},
  {name = "Sticky Ball", set = function(on) game.keep_ball(on) end},
  {name = "Disco Ball", set = function(on)
    if not on then each(function(p) game.tint_ball(p) end) end
  end, tick = function(f)
    if f % 10 == 0 then each(function(p) game.tint_ball(p, hue(f * 4 + p * 96)) end) end
  end},

  -- The level.
  {name = "Rainbow Garibs", set = function(on)
    if not on then
      for k = 0, game.garib_count() - 1 do game.tint_garib(k, 0xFFFFFF) end
    end
  end, tick = function(f)
    if f % 10 == 0 then
      for k = 0, game.garib_count() - 1 do game.tint_garib(k, hue(f * 4 + k * 40)) end
    end
  end},
  {name = "Thick Fog", set = function(on)
    if on then game.set_fog(920, 1000, 0xC0C0C0) else game.set_fog() end
  end},
  {name = "Darkness", set = function(on)
    if on then game.set_fog(880, 1000, 0x000000) else game.set_fog() end
  end},
  {name = "No Checkpoints", set = function(on) game.checkpoints(not on) end},
  {name = "Shadow Clones", set = function(on)
    for p = 0, 15 do
      for j = 0, 2 do
        if on and game.has_player(p) then
          game.clone(p * 3 + j, p, 20 + j * 20)
        else
          game.clone(p * 3 + j)
        end
      end
    end
  end},
  {name = "Glove Cam", frames = SHORT, set = function(on) game.first_person(on and "steady" or "off") end},
  -- At its end the potions' spells end too. A potion that no glove took stays in the level.
  {name = "Potion Party", set = function(on)
    potions = {}
    if not on then
      each(function(p)
        for _, kind in ipairs({"hercules", "speed", "frog", "boomerang", "vanish"}) do
          game.spell(p, kind, 0)
        end
      end)
    end
  end, tick = function(f, left)
    if left % 60 ~= 30 then return end
    each_alive(function(p)
      if (potions[p] or 0) >= 3 then return end
      -- On the glove: it takes the potion at once. Its spell lasts no longer than the effect.
      local x, y, z = game.pos(p)
      for _, kind in ipairs(POTIONS) do
        if game.spawn_pickup(kind, x, y + 5, z, left) then
          potions[p] = (potions[p] or 0) + 1
          return
        end
      end
    end)
  end},
}

-- 1 when effect e may come now: not in a boss level when it says so, and not to a player alone when it says so.
local function allowed(e)
  local t = EFFECTS[e]
  if t.boss == false and BOSS[game.level()] then
    return false
  end
  if t.solo == false and players() < 2 then
    return false
  end
  return true
end

-- The effect of turn k, which comes after the effect `before` (or nil): its place in the table from the mix, never
-- `before`, and the next allowed one when it isn't allowed.
local function effect_of(k, before)
  local pick = mix(game.seed(), game.level(), k) % #EFFECTS + 1
  for _ = 1, #EFFECTS do
    if pick ~= before and allowed(pick) then
      return pick
    end
    pick = pick % #EFFECTS + 1
  end
  return pick
end

local current        -- the effect that is on, or nil
local at = 0         -- the turn that runs now, from GRACE on
local atStart = GRACE -- the frame it started
local atPick         -- turn at's effect
local lastPick       -- the effect of the turn before

-- The effect that should be on at frame f, its turn, the frames it has left and the frames since it started. The game calls it once a frame, in
-- order.
local function wanted(f)
  if f < GRACE then
    return nil, -1, 0, 0
  end
  local slot = every()
  if not atPick then
    atPick = effect_of(at, nil)
  end
  while f - atStart >= slot do
    atStart = atStart + slot
    at = at + 1
    lastPick = atPick
    atPick = effect_of(at, lastPick)
  end
  local into = f - atStart
  local e = atPick
  local length = EFFECTS[e].frames or slot
  if length > slot then
    length = slot
  end
  if into >= length then
    return nil, at, 0, into
  end
  return e, at, length - into, into
end

-- For tests: the name of the effect that is on, or "".
chaosName = ""

function on_join(p)
  game.show(p, "Chaos", 60)
end

function on_frame()
  local f = game.frame()
  keep_trail(f)
  local e, k, left, into = wanted(f)
  if e ~= current or k ~= turn then
    if current and EFFECTS[current].set then
      EFFECTS[current].set(false)
    end
    current, turn = e, k
    chaosName = current and EFFECTS[current].name or ""
    if current and EFFECTS[current].set then
      EFFECTS[current].set(true)
    end
  end
  if current then
    local t = EFFECTS[current]
    if t.tick then
      t.tick(f, left)
    end
    -- An effect that happens at once happens again every AGAIN frames. Its name shows for ONCE frames each time.
    local named, until_ = true, left
    if t.once then
      if into % AGAIN == 0 then
        t.once()
      end
      named = into % AGAIN < ONCE
      until_ = ONCE - into % AGAIN
      if until_ > left then
        until_ = left
      end
    end
    -- The name shows on every screen while the effect lasts. A player who comes in later sees it too. Red Light
    -- shows the light's color.
    if named and until_ % 10 == 0 then
      local show = until_ < 20 and until_ or 20
      local text = t.text and t.text() or t.name
      for p = 0, 15 do
        if game.has_player(p) then
          game.show(p, text, show)
        end
      end
    end
  end
end
