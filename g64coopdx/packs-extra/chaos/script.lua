-- Chaos: every 30 seconds a new random effect changes the game. Its name shows on the screen while it lasts.
--
-- The first effect starts after GRACE frames, once a glove has moved, or after LATEST frames. Each lasts the effect
-- time (every()), until the next one. Some last less, by their `frames`: First Person and Glove Cam SHORT frames, and
-- the hardest ones on the controls and the view HARD frames. The next one comes BREAK frames after them. An effect
-- never lasts longer than the effect time.
--
-- The effects come from a deck of all of them, shuffled with the session's seed (game.seed): every machine draws the
-- same, and another session gets another order. The session's value DRAWN counts the cards drawn, so that the deck
-- goes on from level to level. A new deck starts when all are drawn. An effect with `boss = false` doesn't come in a
-- boss level, one with `solo = false` doesn't come to a player alone, and one with `needs` comes only when that
-- function says so: the deck's next card comes in its place.
--
-- A new effect plays a sound and shows its name large for BIG frames. A bar under the name shows the time left. Red
-- Light's bar has the light's color.
--
-- An effect has `set(on)`, called when it starts and when it ends, and may have `tick(f, left)`, called every frame
-- while it lasts. An effect that happens at once (a heal, a jump to another place) has `once()` instead: it happens
-- at the start and again every AGAIN frames while the effect lasts, and its name is large again each time.
-- Everything an effect changes goes back at its end. The table `EFFECTS` lists them all; the guide
-- (docs/guide/Extra-game-modes.md, "Chaos") has a line for each.
--
-- A small or a large level isn't an effect: the map scaler can only change the scale when the level starts again.
-- No effect locks the exits.

local GRACE = 200   -- frames before the first effect, 20 a second
local LATEST = 400  -- frames until the first effect comes though no glove has moved: the hub's opening is long
local SHORT = 300   -- frames that First Person and Glove Cam last: 15 seconds
local HARD = 200    -- frames that the hardest effects last: 10 seconds
local AGAIN = 200   -- frames between two times of an effect that happens at once: 10 seconds
local BREAK = 60    -- frames between an effect that lasts less than the effect time and the next one: 3 seconds
local BIG = 30      -- frames that a new effect's name is large
local LAST = 60     -- the last frames of an effect, with a tick each second and an orange bar
local DRAWN = 0     -- the session's value that counts the cards drawn

-- The effect time: the option EFFECT TIME, 30 seconds unless the host sets it. A change counts from the next effect on.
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

local turn = -1      -- the turn of the effect that is on, or of the last one
local card = -1      -- the deck's card drawn last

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

-- The tests for an effect's `needs`: the effect would do nothing without them. The hub's chicken and the small animals
-- (kinds from 44 on: flies, bats, fish) aren't enemies that a player notices.
local CHICKEN, ANIMALS = 31, 44
local function enemies_here()
  for k = 0, game.enemy_count() - 1 do
    local _, _, _, kind, alive = game.enemy(k)
    if alive and kind < ANIMALS and kind ~= CHICKEN then return true end
  end
  return false
end
local function garibs_here()
  for k = 0, game.garib_count() - 1 do
    local _, _, _, free = game.garib(k)
    if free then return true end
  end
  return false
end
local function exit_here()
  return game.exit_pos() ~= nil
end
local function any_player(test)
  return function()
    local yes = false
    each(function(p) yes = yes or test(p) end)
    return yes
  end
end
local hurt_here = any_player(function(p) return (game.health(p) or 3) < 3 end)
local other_ball_here = any_player(function(p) return (game.ball_type(p) or 0) ~= 0 end)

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

-- A color of a wheel of 768 steps: red, green, blue and back. No part is under 128: a dark tint makes a ball black.
local function hue(h)
  h = h % 768
  local f = h % 256 // 2
  if h < 256 then
    return 0x808080 | ((127 - f) << 16) | (f << 8)
  elseif h < 512 then
    return 0x808080 | ((127 - f) << 8) | f
  end
  return 0x808080 | (f << 16) | (127 - f)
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
  {name = "Fast Enemies", needs = enemies_here, set = function(on) game.fast_enemies(on) end},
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
    local a = (mix(game.seed(), game.level(), card) % 8) * 0.785398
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
  {name = "Exit Magnet", needs = exit_here, set = function() end, tick = function()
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
    local x, y, z = game.pos(list[mix(game.seed(), game.level(), card) % #list + 1])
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
  {name = "Giant Enemies", needs = enemies_here, set = view("giant_enemies")},
  {name = "Tiny Enemies", needs = enemies_here, set = view("tiny_enemies")},
  {name = "Invisible Enemies", needs = enemies_here, set = view("no_enemies")},
  {name = "Rainbow Gloves", set = view("rainbow")},
  {name = "Wobbly Gloves", set = view("wobbly")},

  -- Enemies.
  {name = "Frozen Enemies", needs = enemies_here, set = enemies("frozen")},
  {name = "Slow Enemies", needs = enemies_here, set = enemies("slow")},
  {name = "Hyper Enemies", needs = enemies_here, set = enemies("hyper")},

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
  {name = "Full Heal", needs = hurt_here, once = function() each_alive(function(p) game.set_health(p, 3) end) end},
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
  {name = "Mad Garibs", needs = garibs_here, set = cheat("mad_garibs"), tick = cheat_again("mad_garibs")},

  -- Balls.
  {name = "Rubber Ball", needs = other_ball_here, set = forms(1)},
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
  {name = "Rainbow Garibs", needs = garibs_here, set = function(on)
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

-- True when effect e may come now.
local function allowed(e)
  local t = EFFECTS[e]
  return not (t.boss == false and BOSS[game.level()]) and not (t.solo == false and players() < 2) and
    not (t.needs and not t.needs())
end

local deck, deckRound = {}, -1

-- The effect on card n: its place in the table. Each #EFFECTS cards are a deck of their own, with every effect once.
local function effect_on(n)
  local round = n // #EFFECTS
  if deckRound ~= round then
    deckRound = round
    for i = 1, #EFFECTS do
      deck[i] = i
    end
    for i = #EFFECTS, 2, -1 do
      local j = mix(game.seed(), round, i) % i + 1
      deck[i], deck[j] = deck[j], deck[i]
    end
  end
  return deck[n % #EFFECTS + 1]
end

-- Draws the next card whose effect may come now and isn't `before`, and has the session count it.
local function draw(before)
  local from = math.max(card + 1, game.session(DRAWN))
  for n = from, from + #EFFECTS do
    local pick = effect_on(n)
    if pick ~= before and allowed(pick) then
      card = n
      game.add_session(DRAWN, n + 1 - game.session(DRAWN))
      return pick
    end
  end
  return 1
end

local current        -- the effect that is on, or nil
local at = 0         -- the turn that runs now
local atPick         -- turn at's effect, nil before the first
local atStart, atLength, atSlot = 0, 0, 0  -- the frame it started, how long its effect lasts, and the whole turn

local function start_turn(f, before)
  local slot = every()
  atStart, atPick = f, draw(before)
  local length = EFFECTS[atPick].frames or slot
  atLength = math.min(length, slot)
  atSlot = math.min(atLength + BREAK, slot)
end

-- True once a glove has gone from the place where it first was.
local from, moved = {}, false
local function gloves_moved()
  each_alive(function(p)
    local x, _, z = game.pos(p)
    if x then
      from[p] = from[p] or {x, z}
      moved = moved or math.abs(x - from[p][1]) + math.abs(z - from[p][2]) > 20
    end
  end)
  return moved
end

-- The effect that should be on at frame f, its turn, the frames it has left and the frames since it started. The game
-- calls it once a frame, in order.
local function wanted(f)
  if not atPick then
    if not gloves_moved() and f < LATEST or f < GRACE then
      return nil, -1, 0, 0
    end
    start_turn(f, nil)
  elseif f - atStart >= atSlot then
    at = at + 1
    start_turn(f, atPick)
  end
  local into = f - atStart
  if into >= atLength then
    return nil, at, 0, into
  end
  return atPick, at, atLength - into, into
end

-- The name, large while it is new, and the bar of the time left.
local function draw_name(t, left, into)
  local red = t.text and game.red_light()
  local text = t.text and t.text() or t.name
  local color = t.text and (red and 0xFF3030 or 0x30FF30) or left <= LAST and 0xFF8020 or 0xFFFFFF
  local big = (t.once and into % AGAIN or into) < BIG
  game.hud_clear()
  if big then
    game.hud_text(-1, 160, 58, text, t.text and color or 0xFFFF60, 2)
  end
  for p = 0, 15 do
    if game.has_player(p) then
      game.show(p, big and "" or text, 6)
    end
  end
  game.hud_box(-1, 160, 65, 1 + 79 * left // atLength, 5, color, 255)
end

-- For tests: the name of the effect that is on, or "".
chaosName = ""

-- The computer's players (the Debug menu's Bots). In Atlantis 1 they walk its way from the start to the exit, x, y and
-- z of each place, and jump where they come no nearer. In the other levels they wander by themselves.
-- Each stops for a moment at every place, a later player for longer.
local ROUTE = {
  {-290, 8, 150}, {0, 57, -142}, {0, 94, -481}, {0, 95, -800}, {0, 93, -1270}, {-40, 130, -1547}, {190, 153, -1775},
  {60, 153, -2016}, {-60, 153, -2256}, {80, 205, -2534}, {80, 211, -2691},
}
local bot = {}      -- by player: the place it walks to, how near it came, and the frames since

local function run_bots()
  for p = 0, 15 do
    if game.level() == 10 and game.has_player(p) and game.bot(p) then
      local x, y, z = game.pos(p)
      local b = bot[p]
      if not y or game.dying(p) then
        bot[p] = nil
        game.press(p)
      else
        if not b then
          -- At the start, or back from a death: the first place that is still ahead.
          b = {at = 1, near = 1e9, stuck = 0, wait = 0}
          bot[p] = b
          while b.at < #ROUTE and ROUTE[b.at][3] > z + 60 do
            b.at = b.at + 1
          end
        end
        local r = ROUTE[b.at]
        local d = ((r[1] - x) ^ 2 + (r[3] - z) ^ 2) ^ 0.5
        if d < b.near - 8 then
          b.near, b.stuck = d, 0
        else
          b.stuck = b.stuck + 1
        end
        if d < 45 and math.abs(r[2] - y) < 70 then
          game.press(p)
          b.wait = b.wait + 1
          if b.wait > p % 4 * 12 then
            -- At the exit the bot walks to and fro.
            b.at, b.near, b.stuck, b.wait = b.at < #ROUTE and b.at + 1 or b.at - 1, 1e9, 0, 0
          end
        else
          -- A jump, and a second one in the air.
          local c = game.frame() % 40
          local jump = b.stuck > 8 or r[2] > y + 25 and d < 200
          game.walk(p, r[1], r[3], jump and (c < 8 or c >= 12 and c < 18) and 0x8000 or 0)
        end
      end
    end
  end
end

function on_start()
  game.tips(false)
end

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
    if not current then
      game.hud_clear()
    end
  end
  if current then
    local t = EFFECTS[current]
    if t.tick then
      t.tick(f, left)
    end
    if t.once and into % AGAIN == 0 then
      t.once()
    end
    if into == 0 or t.once and into % AGAIN == 0 then
      game.sound(-1, "select")
    elseif left <= LAST and left % 20 == 0 then
      game.sound(-1, "tick")
    end
    if into % 5 == 0 or t.text then
      draw_name(t, left, into)
    end
  end
  run_bots()
end

function on_leave(p)
  bot[p], trail[p], from[p] = nil, nil, nil
end
