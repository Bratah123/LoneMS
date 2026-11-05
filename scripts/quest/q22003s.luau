--!strict
-- Delivering the Lunch Box (22003), start script, Anna (1013100). The start act gives the Lunch Box
local evan = require("lib/evan")

if not npc:askAccept("Your #bDad#k forgot his Lunch Box when he left for the farm this morning. Will you #bdeliver this Lunch Box#k to your Dad at the #b#m100030300##k, honey?") then
	npc:sayOk("Oh dear, your father will be so hungry...")
	return
end
if not quest:start() then
	npc:sayOk("Make some room in your Etc inventory first, honey. The Lunch Box won't fit.")
	return
end
npc:sayNext("Heehee, my Evan is such a good kid! Head #bleft after you exit the house#k. Rush over to your Dad, I'm sure he's starving.")
npc:sayNextPrev("Come back to me if you happen to lose the Lunch Box. I'll make his lunch again.")
evan.tutorialImage(user, "s24", 5)
