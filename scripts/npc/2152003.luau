--!strict
-- Belle (2152003), the Police Officer in Edelstein: Request from a Police Officer (23002)
local resistance = require("lib/resistance")

local quest = user:quest(resistance.quest.policeOfficer)
if quest.state == resistance.kNotStarted and quest:canStart() then
	if resistance.offer(npc, quest, {
		"Oh no. Oh no, oh no, oh no! What should I do? If there's even a single worm in one of those potted plants, I'm going to faint, I just know it.",
		"Eeeeeeeek! IS IT A WORM?! Oh. Whew, it's just you, #h #. You're the one who's-- Eh, nevermind.",
		{ me = "Wait, you can't just leave me hanging... The one who's what?" },
	}, "The one who's...agreed to help the folks in Edelstein. Yup! Uh huh! Isn't that right? Well, I do happen to need your help. I want you to eliminate a certain monster for me...", "But this is really, really important. If you don't do it, Edelstein will soon face a terrifyingly terrible danger!") then
		npc:sayOk("Great! What a relief. Just head left and get rid of #r20 Potted Morning Glories#k in #b#m310020100##k. They're causing a huge inconvenience to the people in town.")
	end
	return
end
if quest.state == resistance.kStarted then
	if resistance.finish(npc, user, quest, { [2000000] = 10, [2000003] = 10 }, {
		"You've eliminated the #o150001#s! Very nice. Say, you didn't, er, see any worms or snails or other creepy crawlies on the #o150001#s, did you? No? Good, good. Now it'll be safe for the innocent folks of Edelstein to walk the streets again!",
	}, `Since you're helping people, why don't you go talk to #bDoctor #p{resistance.npc.claudineTown}##k? She's always so busy. I'm sure she could use some help.`) then
		return
	end
	npc:sayOk("You haven't eliminated #r20 Potted Morning Glories#k yet? Are you scared of bugs, too? But we have to keep the roads safe! Then again, I can't force you to do something I'm not even willing to do... Oh me, oh my!")
	return
end
npc:sayOk("Eek! Oh, it's you. Don't sneak up on a police officer like that!")
