-- One Hit: any damage sends the glove back to the level's start. The checkpoints don't work.
--
-- The checkpoints take no touch, so a glove that dies comes back at the level's start.
-- A glove that is hurt and lives is sent to the level's start too, with its health full again.
-- Every machine sees the same hurt: the script reads each glove's health once a frame.

local health = {}            -- by player: the health last frame
local back = {}              -- by player: true when the glove must go back once it can
local hits = {}              -- by player

game.checkpoints(false)

function on_join(p)
  health[p] = game.health(p)
  back[p] = false
  hits[p] = 0
end

function on_leave(p)
  health[p] = nil
end

function on_death(p)
  if hits[p] then
    hits[p] = hits[p] + 1
  end
end

function on_frame()
  for p = 0, 15 do
    if health[p] and game.has_player(p) then
      local h = game.health(p)
      if h < health[p] and h > 0 and not game.dying(p) then
        hits[p] = hits[p] + 1
        back[p] = true
      end
      if back[p] and not game.dying(p) and game.to_start(p) then
        back[p] = false
        game.set_health(p, 3)
        h = 3
      end
      health[p] = h
      if game.frame() % 20 == 0 then
        game.show(p, "One Hit   Hits " .. hits[p], 40)
      end
    end
  end
end
