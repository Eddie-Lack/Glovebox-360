-- Best Friends: the glove can't let go of its ball, and can't leave it behind.
--
-- The release, the throw and the whack do nothing: no glove lets go of its ball by its own move.
-- A glove may still lose its ball another way: an enemy, deep water, a jump off the ball. A glove without its ball
-- for the ball time (limit()) gives up a life and dies. It comes back at its checkpoint with its ball.
-- A glove that comes into the level has GRACE more frames to take its ball first, and a glove that comes back after
-- a death has BACK more.
-- The count stops while the glove dies or comes back.
-- While the count runs, the seconds left show over the glove's ball.

-- Frames a glove may be without its ball: the option BALL TIME, 3 seconds unless the host sets it.
local function limit()
  return game.option(0, "BALL TIME", 3, 1, 10, 1, "S") * 20
end
local GRACE = 100
local BACK = 40

local without = {}           -- by player: frames without the ball

game.keep_ball(true)

function on_join(p)
  without[p] = -GRACE
end

function on_leave(p)
  without[p] = nil
end

function on_frame()
  for p = 0, 15 do
    if without[p] and game.has_player(p) then
      if game.dying(p) then
        without[p] = -BACK
      elseif game.has_ball(p) then
        without[p] = 0
      else
        without[p] = without[p] + 1
        if without[p] >= limit() and game.kill(p) then
          game.take_life(p)
          without[p] = 0
        end
      end
      if without[p] > 0 then
        game.show(p, "No ball " .. (limit() - without[p] + 19) // 20, 10)
      elseif game.frame() % 20 == 0 then
        game.show(p, "Best Friends   Lives " .. game.lives(p), 40)
      end
      -- The whole seconds left, over the ball, for every player to see.
      if without[p] > 0 then
        game.ball_text(p, "" .. math.max(0, (limit() - without[p] + 19) // 20), 2)
      else
        game.ball_text(p, "")
      end
    end
  end
end
