-- Ball Only: the glove can't let go of its ball, and can't leave it behind.
--
-- The release, the throw and the whack do nothing: no glove lets go of its ball by its own move.
-- A glove may still lose its ball another way: an enemy, deep water, a jump off the ball. A glove without its ball
-- for LIMIT frames gives up a life and dies. It comes back at its checkpoint with its ball.
-- A glove that comes into the level has GRACE more frames to take its ball first, and a glove that comes back after
-- a death has BACK more.
-- The count stops while the glove dies or comes back.

local LIMIT = 60             -- 3 seconds, at 20 frames a second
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
        if without[p] >= LIMIT and game.kill(p) then
          game.take_life(p)
          without[p] = 0
        end
      end
      if without[p] > 0 then
        game.show(p, "No ball " .. (LIMIT - without[p] + 19) // 20, 10)
      elseif game.frame() % 20 == 0 then
        game.show(p, "Ball Only   Lives " .. game.lives(p), 40)
      end
    end
  end
end
