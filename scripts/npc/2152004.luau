--!strict
-- Claudine (2152004), the Doctor in Edelstein: Request from a Doctor (23003)
local resistance = require("lib/resistance")

if require("lib/mercedes_story").npcTalk(npc, user) then
	return
end

local acorn = resistance.item.acorn
local quest = user:quest(resistance.quest.doctor)
if quest.state == resistance.kNotStarted and quest:canStart() then
	if resistance.offer(npc, quest, {
		"Hello, #h #. Is something wrong? Do you need me to take a look? Hm? The Headmaster sent you to help people. So you've reached that age already, hm?",
	}, `Well, perfect timing. I could use an assistant. Please gather some #t{acorn}#s from the fruit trees around town. They don't taste like much, but they make quite effective medicine.`, "Come back if you change your mind. I could really use the help.") then
		npc:sayOk(`Thank you. When you hit the #rFruit Trees using regular attacks,#k they drop #t{acorn}#s. Please fetch me #b5#k of them. You'll find the trees all around the town and in the park.`)
	end
	return
end
if quest.state == resistance.kStarted then
	if resistance.finish(npc, user, quest, { [acorn] = -5, [2000000] = 15, [2000003] = 15 }, {
		`Thank you. All of the city's medical supplies were confiscated, so I was running low. What are we going to do when we run out of #t{acorn}#s? Oh no...`,
	}, `How about paying #b#p{resistance.npc.brightonTown}##k the #bStreetsweeper#k a visit next? He's always swamped with work.`) then
		return
	end
	npc:sayOk(`You haven't found #b5 #t{acorn}#s#k yet? You can find Fruit Trees everywhere. Just use #rregular attacks on Fruit Trees#k and #t{acorn}#s will fall from them.`)
	return
end
npc:sayOk("Stay healthy, #h #. With things the way they are, Edelstein can't afford anyone getting hurt.")
