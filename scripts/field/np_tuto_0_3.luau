--!strict
-- Space Station Hectare 2 (552000020): Burke hurries the Jett on, then runs ahead to the hangar
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

-- Burke waits left of the spawn point (2803), facing the player on the floor at y -120
local burkeX, burkeY = 2600, -120
-- His run to the hangar's enter portal (-370)
local burkeRunDistance, burkeRunSpeed = 2970, 100

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.isCompleted(user, tutorial.quest.coveringTheScreen) then
	user:warp(tutorial.field.sceneChange2)
end
tutorial.applyForcedStats(user)
tutorial.ensureStarted(user, tutorial.quest.coveringTheScreen)
if tutorial.hasDone(user, tutorial.escapeKey) then
	return
end
local image = tutorial.balloonImage
local burke = tutorial.placeNpc(field, tutorial.npc.burke, burkeX, burkeY, true)
tutorial.beginWalk(user)
user:forcedInput("none")
tutorial.npcBalloon(user, burke, image.getOnTheAirship)
tutorial.npcBalloon(user, burke, image.hurry)
tutorial.talk(user, {
	tutorial.me("#bBurke#k. You follow me outta here and then you disappear. They're after me, not you."),
	tutorial.by(tutorial.npc.burke, "That's not the way we do things, partner. Get on that ship and light up those engines! We can come up with a real plan later!"),
})
tutorial.balloon(user, image.escapeAllILeft)
user:progressMessage("Follow the arrows to the portal")
if burke ~= 0 then
	field:npcMove(burke, "left", burkeRunDistance, burkeRunSpeed)
end
tutorial.markDone(user, tutorial.escapeKey)
direction.finish(user)
