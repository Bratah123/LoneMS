--!strict
-- Letter Delivery (22510), start script, Gustav (1013103): the act gives no letter, so this does
local evan = require("lib/evan")
local story = require("lib/evan_story")

local letter = story.item.letterFromGustav

if quest.state == story.kStarted then
	if user:hasItem(letter) then
		npc:sayOk("You haven't gone to #b#m100000000##k yet? Take the letter to #b#p1012003##k.")
		return
	end
	if not user:gainItem(letter) then
		npc:sayOk("Make some room in your Etc inventory first.")
		return
	end
	npc:sayOk("Have you lost the letter? I really wonder whose side of the family your clumsiness comes from. Here's another one. Take it to #b#m100000000##k.")
	return
end

story.talk(npc, {
	"You took care of the #o1210111#s? You and that lizard? Well, I'll be. You're stronger than I thought, Evan.",
	"Those pigs have cut down our #t4032453# supply, though, and #m100000000# is waiting for its delivery.",
})
if not npc:askAccept("Would you take this letter to #b#p1012003##k in #b#m100000000##k? It explains why the #t4032453# will be late.") then
	npc:sayOk("Hmm, I suppose it's a long way for you. Let me know if you change your mind.")
	return
end
if not user:canHold(letter) then
	npc:sayOk("Make some room in your Etc inventory first.")
	return
end
if not quest:start() then
	npc:sayOk("You cannot take this on right now.")
	return
end
user:gainItem(letter)
npc:sayOk("Go through the #bFarm Entrance#k to the road by the beach, then on to #b#m100000000##k. Be careful out there.")
evan.tutorialImage(user, "s31", 13, true)
