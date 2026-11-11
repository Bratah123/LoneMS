--!strict
-- Black Bark (9270086) in Wrecked Airship 1 (552000030): finds the Jett and opens the way out
local tutorial = require("lib/jett_tutorial")

local me = { playerSpeaks = true }

if not tutorial.isTutorialJett(user) then
	npc:sayOk("Whew... How am I going to clean all this up?")
	return
end
if tutorial.hasDone(user, tutorial.blackBarkKey) then
	npc:sayOk("The way out is up top. Watch your step, this wreck is still smoking.")
	return
end
npc:sayNext("Whew... How am I going to clean all this up?")
npc:sayNext("Whoa! You're awake! You came crashing out of the sky in this... whatever this thing is. Lucky to be alive, if you ask me.")
npc:sayNext("Where... am I? What happened to the station?", me)
npc:sayNext("Station? Never heard of it. You're in Maple World, friend. Name's Black Bark, I'm with the crew of the Nautilus.")
tutorial.markDone(user, tutorial.blackBarkKey)
npc:sayOk("The Captain will want a word with you. Climb on out through the hatch up top, I'll be right behind you.")
