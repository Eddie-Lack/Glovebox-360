-- First Person (Steady): you see the game from your glove's eyes, in every level, and the view looks the way you go.
--
-- The view stays level. It turns smoothly toward the way your glove travels. Cartwheels, L-mashing and the glove's
-- other spins don't turn it. The stick works from your heading: up walks forward, down turns you round, left and
-- right turn you. The game's own camera keeps running, and comes back where the game holds it: in its scenes, the
-- menus and C-up's look-around mode.
-- Each player sees their own glove's view. Other players still see your glove.

game.first_person("steady")

function on_join(p)
  game.show(p, "First Person (Steady)", 60)
end
