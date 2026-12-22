-- Swarm: waves of the level's own enemies come for the players. Each enemy a player's glove or ball beats is a
-- point. A hit to a glove costs a point, not health. The first player to reach the goal wins, and the level's exits
-- open for everyone.
--
-- It shows what a game mode can do with a script alone: its own enemies (game.spawn_enemy), its own rules (the
-- hooks before_hurt and the event on_enemy_death), and its own HUD (game.hud_box and game.hud_text).

-- The levels that play Swarm: the worlds' three levels, by number. Hubs, bosses and bonus levels play as usual.
local LEVELS = {
  [10] = true, [11] = true, [12] = true,  -- Atlantis
  [15] = true, [16] = true, [17] = true,  -- Carnival
  [20] = true, [21] = true, [22] = true,  -- Pirates
  [25] = true, [26] = true, [27] = true,  -- Prehistoric
  [30] = true, [31] = true, [32] = true,  -- Fear
  [35] = true, [36] = true, [37] = true,  -- Space
}
local FIRST = 200  -- the first wave's frame, 20 a second
local FAR = 250    -- how far from a glove a new enemy comes in
local SAFE = 40    -- frames after a hit before the next hit costs a point

-- The points to win: the option GOAL, 10 unless the host sets it.
local function goal()
  return game.option(0, "GOAL", 10, 5, 30, 5)
end

-- The time between waves: the option WAVE TIME, 15 seconds unless the host sets it.
local function waveTime()
  return game.option(1, "WAVE TIME", 15, 5, 60, 5, "S") * 20
end

local on = LEVELS[game.level()] ~= nil
local kinds = {}     -- the kinds of the level's enemies, in the order of the level's table
local kind = nil     -- the kind that game.spawn_enemy took
local points = {}    -- by player
local safeUntil = {} -- by player: the frame until which a hit costs nothing
local nextWave = FIRST
local wave = 0
local winner = nil

-- The HUD: a box at the bottom middle, between the game's health and lives, with this player's points, and the
-- next wave, or the winner, under them.
local function draw()
  game.hud_clear()
  game.hud_box(-1, 160, 214, 126, 28, 0x101828, 180)
  for p = 0, 15 do
    if game.has_player(p) then
      game.hud_text(p, 160, 208, "POINTS " .. (points[p] or 0) .. "/" .. goal(), 0xFFD040)
    end
  end
  if winner then
    game.hud_text(-1, 160, 220, "PLAYER " .. (winner + 1) .. " WINS", 0x60FF60)
  elseif kind == nil and wave > 0 then
    game.hud_text(-1, 160, 220, "NO WAVES HERE", 0xFF8060)
  else
    game.hud_text(-1, 160, 220, "WAVE " .. (wave + 1) .. " IN " .. ((nextWave - game.frame()) // 20 + 1), 0xFFFFFF)
  end
end

-- One enemy for each player, FAR from the glove in a random direction. The first kind that the level can take is
-- the wave's kind from then on.
local function sendWave()
  wave = wave + 1
  for p = 0, 15 do
    if game.has_player(p) and not game.dying(p) then
      local x, y, z = game.pos(p)
      local a = game.random() * 6.2831853
      local ex, ez = x + FAR * math.cos(a), z + FAR * math.sin(a)
      if kind then
        game.spawn_enemy(kind, ex, y + 30, ez)
      else
        for _, k in ipairs(kinds) do
          if game.spawn_enemy(k, ex, y + 30, ez) then
            kind = k
            break
          end
        end
      end
    end
  end
end

function on_start()
  if not on then
    return
  end
  for k = 0, game.enemy_count() - 1 do
    local _, _, _, enemyKind = game.enemy(k)
    if enemyKind then
      kinds[#kinds + 1] = enemyKind
    end
  end
  game.lock_exit(true)
end

function on_join(p)
  if on then
    points[p] = points[p] or 0
    game.show(p, "Swarm", 60)
  end
end

function on_enemy_death(k, p)
  if not on or winner or p == nil or not game.has_player(p) then
    return
  end
  points[p] = (points[p] or 0) + 1
  if points[p] >= goal() then
    winner = p
    game.lock_exit(false)
    for q = 0, 15 do
      if game.has_player(q) then
        game.show(q, q == p and "You win!" or "Player " .. (p + 1) .. " wins", 100)
      end
    end
  end
end

-- A hit costs a point, not health. Inside a hook, only the script's own values and a few calls may be used.
function before_hurt(p, points_of_hit)
  if not on or winner then
    return nil
  end
  if game.frame() >= (safeUntil[p] or 0) then
    safeUntil[p] = game.frame() + SAFE
    if (points[p] or 0) > 0 then
      points[p] = points[p] - 1
    end
  end
  return false
end

function on_frame()
  if not on then
    return
  end
  if not winner and game.frame() >= nextWave then
    sendWave()
    nextWave = game.frame() + waveTime()
  end
  if game.frame() % 10 == 0 then
    draw()
  end
end
