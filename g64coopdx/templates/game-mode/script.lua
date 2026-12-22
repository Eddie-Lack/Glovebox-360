-- A starter game mode: Garib Rush. The first player to take GOAL garibs in a level wins that level.
-- Make your own pack from it with g64pack make (templates/game-mode/README.md), then change what you like.
-- docs/script-reference.md lists every call, and docs/scripts.md says how a script runs.

-- The host sets this option on the mode's page in MODS. 0 is the option's number. The value is 10 until the host
-- changes it, from 5 to 50 in steps of 5.
local function goal()
  return game.option(0, "GOAL", 10, 5, 50, 5)
end

local start = {}  -- each player's garibs when they came into this level
local winner = nil

-- A player came into this level.
function on_join(p)
  start[p] = game.garibs(p) or 0
  game.show(p, "Garib Rush: take " .. goal() .. " garibs first", 100)
end

-- A player left this level.
function on_leave(p)
  start[p] = nil
end

-- A player took a garib.
function on_garib(p)
  if winner ~= nil or start[p] == nil then
    return
  end
  local got = (game.garibs(p) or 0) - start[p]
  if got >= goal() then
    winner = p
    -- The session's value 0 counts the levels won. Every level of the session sees it.
    game.add_session(0, 1)
    for q = 0, 15 do
      if game.has_player(q) then
        game.show(q, "Player " .. (p + 1) .. " wins this level!", 150)
      end
    end
  end
end

-- One of the session's values changed.
function on_session(k)
  if k == 0 then
    game.log("levels won so far: " .. game.session(0))
  end
end

-- Every frame, 20 a second: each player's count at the top of their screen.
function on_frame()
  game.hud_clear()
  for p = 0, 15 do
    if start[p] ~= nil and game.has_player(p) then
      local got = (game.garibs(p) or 0) - start[p]
      game.hud_text(p, 160, 16, "GARIBS " .. got .. " / " .. goal())
    end
  end
end
