--!strict
-- Frilly (1540105): one Lucky Ticket per player while she visits the plaza
local rewards = require("lib/star_planet_rewards")

if not npc:askYesNo("Hi there! I'm giving away Lucky Tickets. Three Lucky marks win the grand prize! Want to scratch one?") then
	return
end
local code, marks, canRedraw = user:drawStarPlanetLuckyTicket()
if code ~= rewards.claim.done then
	npc:sayOk(if code == rewards.claim.alreadyClaimed then "You already scratched your ticket this time. Good luck next time!" else rewards.refusal(code))
	return
end
npc:sayNext(`Let's see... your ticket shows #b{marks}#k Lucky mark(s)!`)
if canRedraw and marks < 3 then
	if npc:askYesNo("Your Trial and Error blessing lets you scratch once more, and the new ticket replaces this one. Try again?") then
		local redrawCode, redrawn = user:redrawStarPlanetLuckyTicket()
		if redrawCode == rewards.claim.done then
			npc:sayNext(`Your new ticket shows #b{redrawn}#k Lucky mark(s)!`)
		end
	end
end
local claimCode, points = user:claimStarPlanetLuckyTicket()
if claimCode ~= rewards.claim.done then
	npc:sayOk(rewards.refusal(claimCode))
	return
end
npc:sayOk(`Here are #b{points}#k Star Points for your ticket. Thanks for playing!`)
