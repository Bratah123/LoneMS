--!strict
-- Anna (1013100), Living Room (100030101): Evan's mother, and a new Lunch Box for Delivering the Lunch Box (22003)
local evan = require("lib/evan")

if evan.isStarted(user, evan.quest.deliveringTheLunchBox) and not user:hasItem(evan.item.lunchBox) then
	npc:sayNext("You lost the Lunch Box? Your clumsiness comes from your father's side of the family.")
	if not user:gainItem(evan.item.lunchBox) then
		npc:sayOk("I packed a fresh one, but your Etc inventory is full. Make some room and come back, honey.")
		return
	end
	npc:sayOk("Here, I packed a fresh #b#t4032448##k. Take it to your father at the #b#m100030300##k.")
	return
end
if user:questState(evan.quest.strangeDream) == evan.kNotStarted then
	npc:sayOk("Good morning, Evan. Did you sleep well?")
	return
end
if evan.isDragonJob(user.job) then
	npc:sayOk("Evan, you've been out and about so much lately. Make sure you eat well, and come home safe.")
	return
end
npc:sayOk("Evan, honey, be careful when you play outside. And listen to your brother.")
