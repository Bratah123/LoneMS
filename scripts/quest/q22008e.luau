--!strict
-- Chasing away the Foxes (22008), end script, Utah (1013101): the Beginner Magician's Wand
local evan = require("lib/evan")

-- The experience Utah gives with the wand
local rewardExp = 910

local me = { playerSpeaks = true }
local reward = { [evan.item.beginnerMagiciansWand] = 1 }
if not user:canExchange(reward) then
	npc:sayOk("You defeated the Treacherous Foxes? I have something for you, but your Equip inventory is full. Make some room first.")
	return
end
npc:sayNext("Did you defeat the Treacherous Foxes?")
npc:sayNextPrev("#bWhat happened to slaying the Foxes left behind?#k", me)
npc:sayNextPrev("Oh that? Haha, I did chase them, sort of. But I wanted to make sure they did not catch up to you. I wouldn't want you eaten by a Treacherous Fox or anything. So I just let them be.")
npc:sayNextPrev("#bAre you sure you weren't just hiding because you were scared of the Foxes?#k", me)
npc:sayNextPrev("What? No way! Sheesh, I fear nothing!")
npc:sayNextPrev("#bWatch out! There's a Treacherous Fox right behind you!#k", me)
npc:sayNextPrev("Eeeek! Mommy!")
npc:sayNextPrev("You little brat! I'm your older brother. Don't you mess with me! Your brother has a weak heart, you know. Don't surprise me like that!")
npc:sayNextPrev("#b(This is why I don't want to call you Older Brother...)#k", me)
npc:sayNextPrev(`Hmph! Anyway, I'm glad you were able to defeat the Treacherous Foxes. As a reward, I'll give you something an Adventurer gave me a long time ago. Here you are.\r\n\r\n#fUI/UIWindow2.img/QuestIcon/4/0#\r\n#v{evan.item.beginnerMagiciansWand}# #t{evan.item.beginnerMagiciansWand}#\r\n#fUI/UIWindow2.img/QuestIcon/8/0# {rewardExp} exp`)
if quest.state ~= evan.kStarted or not quest:complete() then
	return
end
user:exchange(reward)
user:gainExp(rewardExp)
npc:sayNext("#bThis is a weapon that Magicians use. It's a Wand.#k You probably won't really need it, but it'll make you look important if you carry it around. Hahaha.")
npc:sayNextPrev("Anyway, the Foxes have increased, right? How weird is that? Why are they growing day by day? We should really look into it and get to the bottom of this.")
