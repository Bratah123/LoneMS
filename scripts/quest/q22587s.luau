--!strict
-- Map of Turtle Island (22587), start script, Captain Hwang (2092001): accepting sails to the pirates
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Are you an explorer? I feel a strangely powerful energy emanating from you. I suppose you've come to see me. What is it that you need?",
	{ me = "Do you have the #t4032472#?" },
	"You must be talking about the island I saw while fishing far out at sea. Yes. I have the map. I can't go out there anymore because of pirates, but I've still got the maps.",
	{ me = "Could you give me the #t4032472#?" },
	"There are lots of reefs near that island. And the winds are so strong, it is nearly impossible to approach. The island looks like a turtle covered in snow, hence its name. Still want it?",
	{ me = "Yes, I'd still like the map." },
}, "Alright, I'll give you the map if you do me one favor. Eliminate #r100 #o9001029#s#k and #r100 #o9001030#s#k at the Red-Nose Pirates' hideout. I'll send you there when you accept.", "Think it over. Those pirates aren't going anywhere.") then
	return
end
user:warp(story.field.pirateHideout)
