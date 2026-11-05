--!strict
-- Gustav (1013103), Farm Center (100030300): Evan's father, the Empty Lunch Box (22006) and the Piglet (22005)
local evan = require("lib/evan")

if evan.isStarted(user, evan.quest.returningTheEmptyLunchBox) and not user:hasItem(evan.item.emptyLunchBox) then
	npc:sayNext("Now, now, it looks like you dropped the #t4032450#. It's a good thing I found it.")
	if not user:gainItem(evan.item.emptyLunchBox) then
		npc:sayOk("Make some room in your Etc inventory, kiddo, and I'll hand it back.")
		return
	end
	npc:sayOk("Here, why don't you take this #bhome#k to your mother.")
	return
end
if evan.isStarted(user, evan.quest.rescuingThePiglet) and not user:hasItem(evan.item.piglet) then
	if user:questState(evan.quest.pigletRescued) == evan.kCompleted then
		user:quest(evan.quest.pigletRescued):setRecord("")
	end
	npc:sayOk(`You didn't find that #p{evan.npc.piglet}# yet? It's probably around the #m{evan.field.lushForest}# somewhere. You can enter it by heading to your #bupper left#k.`)
	return
end
if evan.isDragonJob(user.job) then
	npc:sayOk("Evan! Working hard, are you? The farm's been a lot calmer since you started helping out.")
	return
end
npc:sayOk("What is it, Evan? I'm a little busy with the farm work right now...")
