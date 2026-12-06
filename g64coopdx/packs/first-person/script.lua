-- First Person: you see the game through your glove's eyes, in every level.
--
-- The view turns, tips and rolls with your glove. A cartwheel turns it head over heels. The stick works from your
-- heading: up walks forward, down turns you round, left and right turn you. The game's own camera keeps running,
-- and comes back where the game holds it: in its scenes, the menus and C-up's look-around mode.
-- Each player sees their own glove's view. Other players still see your glove.

game.first_person("always")

function on_join(p)
  game.show(p, "First Person", 60)
end
