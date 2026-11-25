--!strict
-- Fuzz (1540205), Star One Card: the game's matching window

if not user:openStarPlanetMatching(1) then
	npc:sayOk("Star One Card can't be played right now. Come back a little later!")
end
