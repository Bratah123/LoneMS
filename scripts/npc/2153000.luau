--!strict
-- Stephan (2153000) on the Road to the Mine: Secret Proposition (23946) and the Black Wings Hat (23947)
local resistance = require("lib/resistance")

local hat = resistance.item.blackWingsHat
local proposition = user:quest(resistance.quest.secretProposition)
local disguise = user:quest(resistance.quest.purchasingADisguise)

if proposition.state == resistance.kNotStarted and proposition:canStart() then
	resistance.talk(npc, {
		"Hehehe, this must be your first time at the Mine. The Mine is where the Black Wings, who are occupying the Edelstein, have set up their stronghold. You can't just waltz right in.",
	})
	if not npc:askAccept("There is a way, though. A secret method. Interested? If so, talk to me. I'll be around...") then
		npc:sayOk("I won't force you. If there is another way, you're more than welcome to try it. IF there is another way...")
		return
	end
	if not proposition:start() then
		return
	end
end
if proposition.state == resistance.kStarted then
	npc:sayNext("All right. I'll tell you. It's really not as hard as you think.")
	if not proposition:complete() then
		return
	end
end
if disguise.state == resistance.kStarted then
	if user.money < resistance.hatPrice then
		npc:sayOk(`What?? You don't have the #b{resistance.hatPrice} Mesos#k yet? Geez, I picked the wrong customer. Don't you want to enter the mine?`)
		return
	end
	if not user:canExchange({ [hat] = 1 }) then
		npc:sayOk("Make some room in your Equip inventory first, or where will you put my hat?")
		return
	end
	if not npc:askYesNo(`Did you bring the #b{resistance.hatPrice} Mesos#k? Good, good. Let's make the trade.`) then
		return
	end
	if not disguise:complete() then
		return
	end
	npc:sayNext("You'll be able to pass by the gatekeepers at the Mine Entrance freely if you #bwear#k that. They are the only ones who are watching, so once you make it past them, no one will care what you're wearing. Hehe...")
	npc:sayNextPrev("Come back to me if you lose the hat. I should have received a new hat by the time you come back. Hehe...")
	return
end
if disguise:canStart() then
	resistance.talk(npc, {
		"See, I'm a member of the Black Wings. I'm allowed to enter the Mine. So, if you wear my hat, the gatekeepers won't stop you from entering.",
		`Obviously, my hat likes mesos. You'll have to give me some. I'll give you the #b#t{hat}##k in exchange for some mesos...`,
	})
	if not npc:askAccept("It's not like any of the bosses check on this kind of thing. Besides, money is the most important thing in this world. I've got to make some somehow...") then
		npc:sayOk("You don't have to buy it if you don't want to. There are a lot of others who want it.")
		return
	end
	if disguise:start() then
		npc:sayOk(`That'll cost you #b{resistance.hatPrice} Mesos#k. It's really not that expensive... although I got it for free... Just let me know when you have enough money.`)
	end
	return
end
npc:sayOk("Hehehe... Need something? Everything has a price around here.")
