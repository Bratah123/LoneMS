--!strict
-- Sandwich for Breakfast (22002), start script, Utah (1013101): the Handmade Sandwich
local evan = require("lib/evan")

npc:sayNext("Did you feed Bull Dog? Then you should have some breakfast now, Evan. Today's breakfast is a Handmade Sandwich. I brought it with me. Hee hee. I was going to eat it myself if you didn't agree to feed Bull Dog.")
if not npc:askAccept("Here, I'll give you this #bSandwich#k, so #bgo talk to Mom when you finish eating#k. She says she has something to tell you.") then
	npc:sayOk("Not hungry? Fine, more for me.")
	return
end
if not user:canHold(evan.item.sandwich) then
	npc:sayOk("Make some room in your Use inventory first.")
	return
end
if not quest:start() then
	return
end
user:gainItem(evan.item.sandwich)
npc:sayOk("#b(Mom has something to say? Eat the Handmade Sandwich and head back inside the house.)#k", { playerSpeaks = true })
evan.tutorialImage(user, "s22", 3)
