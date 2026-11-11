--!strict
-- Challenge: Recharge! (25837), start script, quest window: the challenge starts with QR 25838 at 0
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local count = angelicBuster.kRechargeChallengeCount

if quest.state ~= angelicBuster.kNotStarted then
	eskalade:sayOk(`Keep fighting until you #e#bRecharge {count} times#n#k. I'm counting!`)
	return
end
eskalade:sayNext("Explanations are boring. The best way to learn is to get out there and feel my power for yourself.")
if not eskalade:askAccept(`Battle the monsters around #b#m{angelicBuster.field.pantheon}##k until you #e#bRecharge {count} times#n#k. Ready?`) then
	eskalade:sayOk("Scared? Don't be. I'll be right here in your ring the whole time.")
	return
end
if not quest:forceStart() then
	return
end
user:quest(angelicBuster.quest.rechargeRecord):setRecord("0")
eskalade:sayOk(`Off you go! Use a skill until it goes dark, then keep attacking until it Recharges. Do that {count} times and come tell me.`)
