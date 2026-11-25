--!strict
-- Star Fortune Teller (1540103): one fortune a day, a 30 minute buff and maybe an autograph
local rewards = require("lib/star_planet_rewards")

if not npc:askYesNo("The stars have something to say about you today. Would you like to hear your fortune?") then
	return
end
local code, buff, autograph = user:tellStarPlanetFortune()
if code ~= rewards.claim.done then
	npc:sayOk(if code == rewards.claim.alreadyClaimed then "The stars only speak once a day. Come back tomorrow!" else rewards.refusal(code))
	return
end
if buff == 0 then
	npc:sayNext("What luck! The stars smile on you in every way today. All four blessings are yours for 30 minutes!")
else
	npc:sayNext(`The stars grant you #b#t{buff}##k for 30 minutes.`)
end
if autograph then
	npc:sayOk("And look at that, a star left you an autograph! That's worth a few Star Points.")
else
	npc:sayOk("May your games go well!")
end
