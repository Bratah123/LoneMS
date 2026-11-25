--!strict
-- Floppy, World Event Presenter (1540102): the world event guide and the prizes
local worldEvent = require("lib/star_planet_world_event")

local prizes = {}
for _, kind in { worldEvent.kind.bingo, worldEvent.kind.rps } do
	if user:hasStarPlanetEventPrize(kind) then
		table.insert(prizes, kind)
	end
end

local choices = { "What are the world events?" }
if #prizes > 0 then
	table.insert(choices, "I won a world event!")
end
local choice = npc:askMenu("Hi! I'm Floppy, the World Event Presenter. What can I do for you?", choices)
if choice == 0 then
	npc:sayNext("Every hour in the afternoon and evening, the plaza holds world events. When an invitation pops up over your head, click it to join!")
	npc:sayNext("#bStar Bingo#k: mark the numbers I call on your card and press Bingo when a line is complete. The fastest players win Star Points.")
	npc:sayNext("#b1 vs 100 Rock-Paper-Scissors#k: beat my hand round after round. The last player standing wins the most!")
	npc:sayOk("#bFrilly#k also hands out Lucky Tickets now and then, and celebrities pose for photos on the plaza. Don't miss them!")
elseif choice == 1 then
	worldEvent.givePrize(npc, user, prizes[1])
end
