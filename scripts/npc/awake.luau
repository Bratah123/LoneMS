--!strict
-- Lilin (1202000), Ice Cave (140090000): the hero wakes, then Lilin tells the story and hires herself as the tutor
local aran = require("lib/aran")

local player = { playerSpeaks = true }
-- QuestEx key of the first talk, which ends on the face scene
local wokeKey = "awake"

aran.forgetTutorialSkills(user)
if user.job ~= aran.job.legend then
	npc:sayOk("Do you have any questions? Then please ask!")
	return
end
if not aran.hasSeen(user, wokeKey) then
	npc:sayNext("You've finally awoken...!")
	npc:sayNextPrev("And you are...?", player)
	npc:sayNextPrev("The hero who fought against the Black Mage... I've been waiting for you to wake up!")
	npc:sayNextPrev("Who... Who are you? And what are you talking about?", player)
	npc:sayNextPrev("And who am I...? I can't remember anything... Ouch, my head hurts!", player)
	aran.markSeen(user, wokeKey)
	user:showReservedEffect(aran.scenePath("face"))
	return
end
npc:sayNext("Are you alright?")
npc:sayNextPrev("I can't remember anything. Where am I? And who are you...?", player)
npc:sayNextPrev("Stay calm. There is no need to panic. You can't remember anything because the curse of the Black Mage erased your memory. I'll tell you everything you need to know...step by step.")
npc:sayNextPrev("You're a hero who fought the Black Mage and saved Maple World hundreds of years ago. But at the very last moment, the curse of the Black Mage put you to sleep for a long, long time. That's when you lost all of your memories.")
npc:sayNextPrev("This island is called Rien, and it's where the Black Mage trapped you. Despite its name, this island is always covered in ice and snow because of the Black Mage's curse. You were found deep inside the Ice Cave.")
npc:sayNextPrev(`My name is #p{aran.npc.lilin}# and I belong to the clan of Rien. The Rien Clan has been waiting for a hero to return for a long time now, and we finally found you. You've finally returned!`)
npc:sayNextPrev("I've said too much. It's okay if you don't really understand everything I just told you. You'll get it eventually. For now, #byou should head to town#k. I'll stay by your side and help you until you get there.")
user:hireTutor(true)
user:warp(aran.field.coldForest1, "st00")
