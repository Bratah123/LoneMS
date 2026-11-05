--!strict
-- In Search of a Cool Saddle (22403), start script, Neinheart (1101002) in Ereve
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"What gives you the right to step into #m130000000# without permission? State your name, job, and purpose. If you lie or if your purpose is not adequate, you will not be allowed to enter.",
	{ me = "This is a restricted area? But I've seen so many people enter and leave freely..." },
	"This island may only be accessed by Empress Cygnus's Knights. Since you did not realize this, I will let it slide. Now leave immediately.",
	{ me = "Wa..wait! Can you just answer one question?" },
	"Oh? You do have a purpose here then? Then state your name, job, and purpose.",
	{ me = "Okay... Evan. Dragon Master. Searching for a saddle. Look, all I need is a saddle so I can ride a Dragon, and I heard you can find great ones here." },
	"Dragon Master? Are you like a Magician that commands a Bahamut?",
	{ me = "Huh? Er, no...I don't think so?" },
	"Hm! You're a strange one. Dragon Master... Never heard of it. I must make a note to look into that. You asked about a saddle?",
	"The Knights' saddles aren't made here. We just don't have the resources for that. We outsource our saddle production.",
}, "Would you like to find out where?", "Then leave #m130000000# at once.") then
	return
end
npc:sayOk("All of the saddles for the Knights are made by #b#p2060005##k in the #b#m230000000##k. Please go there and leave #m130000000#.")
