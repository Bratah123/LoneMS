--!strict
-- Black Bark (9270086) in Wrecked Airship 1 (552000030): the core, and the red head who left the wreck
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

local me = { playerSpeaks = true }

if not tutorial.isTutorialJett(user) then
	npc:sayOk("Whew... How am I going to clean all this up?")
	return
end
if tutorial.hasDone(user, tutorial.blackBarkKey) then
	npc:sayOk("I swear I saw something black and red dive out of that wreckage before I came up, but I thought it was just a trick of the eye.")
	return
end
npc:sayNext("What are you thinking, crashing that hunk of junk on my beaches? You're helpin' me clean up.")
npc:sayNext("Have you seen a #bblue pendant#k around here?", me)
npc:sayNext(`#i{tutorial.item.core}# It looks like this. My dad gave it to me... and he wasn't one to hand out goodies. I gotta get it back...`, me)
npc:sayNext("You come hurtling out of the sky at a thousand miles an hour, explode, and you're already askin' about fancy necklaces? I like your style.")
npc:sayNext("(The core must have saved my hide... but I don't feel its power anymore.)", me)
npc:sayNext("Have you seen a guy with clothes like mine? He was with me...", me)
npc:sayOk("I swear I saw something black and red dive out of that wreckage before I came up, but I thought it was just a trick of the eye.")
tutorial.markDone(user, tutorial.blackBarkKey)
tutorial.beginWalk(user)
tutorial.balloon(user, tutorial.balloonImage.redHead)
npc:sayOk("(That sorta sounds like #bBurke#k. He must be scouting the area for enemies. Couldn't ask for a better sidekick.)", me)
direction.finish(user)
