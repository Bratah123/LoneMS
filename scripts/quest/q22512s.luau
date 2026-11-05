--!strict
-- The Dragon Master's Calling (22512), start script, Mir (1013000)
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Master, master! I think I know now what a Dragon Master is called to do!",
	{ me = "What do you mean?" },
	"It's to help people in trouble! Just like when you helped Chief Stan! A Dragon Master should help people!",
}, "Let's look for #btroubled people in #m100000000##k! Come on, master!", "Aww. Helping people is what heroes do!") then
	return
end
npc:sayOk("There must be someone in #m100000000# who dearly needs our help. Hmm... Maybe a #bpretty girl#k!")
