--!strict
-- The New Explorer (32203), start script, Mai (10301) in Snail Park (4000012)
local island = require("lib/maple_island")

local me = { playerSpeaks = true }

npc:sayNext("Ohmygoodness! Hi! I'm Mai, an aspiring hero. It took me four years, but I just completed my freshman year at hero school. You must be a new #bExplorer#k.")
npc:sayNextPrev("A new... #bExplorer#k? What's that?", me)
npc:sayNextPrev("This was on that test I flunked ten times... Oh, right! Explorers are people who come to Maple World from other worlds! They start their journey right here on #bMaple Island#k.")
npc:sayNextPrev("I'm on... #bMaple Island#k?", me)
npc:sayNextPrev("You sure are. We used to be just some tiny island, but then Explorers started popping out. Now, we even got our own outhouse!")
npc:sayNextPrev(`So, your name is #b{user.name}#k, right? You have two options now. You can listen to some explanations about starting out, take a few small tests, get some free gifts and become my new best friend in the entire world...`)
npc:sayNextPrev("Or you can be teleported straight to town, but you'll miss out on my gifts... and I'll be super lonely and sad.")

local choice = npc:askMenu("What do you say?", {
	"I'll be your friend, Mai! (Go through the tutorial and get free equipment.)",
	"I don't need you, Mai! (Skip the tutorial and teleport straight to town.)",
})

if choice == 0 then
	npc:sayNext("REALLY?! I'll fill you in on everything you need to know. I promise!")
	if quest:forceStart() then
		quest:complete()
	end
	return
end

npc:sayNext("I knew you'd pick that. Everyone always does... I'll send you to Amherst right away and hope that the next Explorer will want to be my friend.")
npc:sayNextPrev("Make sure you talk to Chief Lucas when you get to Amherst! He's really smart and will give you some great advice.")
if quest:forceStart() and quest:complete() then
	island.begin(user, island.quest.townChief)
	user:warp(island.field.amherst, 0)
end
