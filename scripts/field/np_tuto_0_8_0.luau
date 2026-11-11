--!strict
-- Node 0 of Wrecked Airship 2 (552000040): Burke on the rock pillar takes the core, then Scene Change 3
local tutorial = require("lib/jett_tutorial")

-- The rock pillar's top, right of node 0 (-679)
local pillarX, pillarY = -393, 25
-- Effect.wz DirectionNewPirate effect/tuto/monAttack0 / 1: 1000 ms blank, then the bolts
local boltMs = 7810
local boltShownMs = 1540
-- Placed so both bolts fall from the pillar onto the avatar
local bolt0X, bolt1X, boltY = -150, 60, -300
-- effect/tuto/pirateAttack: 6 frames of 200 ms, the blast at the avatar's feet
local blastMs = 1200

local me, by = tutorial.me, tutorial.by
local image = tutorial.balloonImage
local hoodedBurke = tutorial.npc.hoodedBurke

user:forcedInput("none")
tutorial.balloon(user, image.thisWay)
local burke = tutorial.placeNpc(field, hoodedBurke, pillarX, pillarY, false)
tutorial.talk(user, { me("#bBurke#k! What's with the outfit?") })
tutorial.balloon(user, image.burkeAsk)
tutorial.bothBalloons(user, burke, image.npcExclaim, image.exclaim)
tutorial.balloon(user, image.burkeShout)
tutorial.talk(user, {
	me("S-seriously, #bBurke#k, what's with the creepy get-up? Are you-- THE CORE!"),
	me("I knew you were the best sidekick ever! Toss me the core and I'll get us off of this backwater planet!"),
})
tutorial.npcBalloon(user, burke, image.npcSilence)
tutorial.npcBalloon(user, burke, image.giveBackTheCore)
tutorial.talk(user, { by(hoodedBurke, "Do you feel powerless without it? Do you feel like you can't really make a difference in the world?") })
user:showDirectionEffect(tutorial.effect("effect/tuto/monAttack0"), boltMs, bolt0X, boltY)
user:showDirectionEffect(tutorial.effect("effect/tuto/monAttack1"), boltMs, bolt1X, boltY)
user:delay(boltShownMs)
user:showDirectionEffect(tutorial.effect("effect/tuto/pirateAttack"), blastMs, 0, 0)
user:forcedInput("down")
user:delay(blastMs)
tutorial.bothBalloons(user, burke, image.hehHehHeh, image.grr)
tutorial.balloon(user, image.howCouldYou)
tutorial.talk(user, { me("Wh-what do you think you're doing?! Stop jokin' around and give me that core before I start rethinking our friendship!") })
tutorial.npcBalloon(user, burke, image.aFriend)
tutorial.talk(user, {
	by(hoodedBurke, "You really thought of me as a friend? All my life, I walked in your shadow. No matter how much I trained, I couldn't surpass the power of your core."),
	by(hoodedBurke, "Letting you live the life I've had to lead is my last gift to you, friend."),
	me("Nobody outside my family can use the core. You know that! It ain't gonna be anything but a useless rock to you!"),
	by(hoodedBurke, "Then it'll be a useless rock to the both of us and we'll finally be equals... the way it was meant to be. Now, farewell..."),
	me("Wait! Just, just tell me you didn't assassinate the king. Tell me you didn't do it, #bBurke#k..."),
	by(hoodedBurke, "We've all got secrets, and that's one I'm not ready to give up just yet."),
})
if burke ~= 0 then
	field:removeNpc(burke)
end
tutorial.talk(user, {
	me("#bBurke#k..."),
	me("#bBurke#k... it... it didn't have to be like this... ugh..."),
})
user:forcedInput("none")
tutorial.moveOn(user, tutorial.field.sceneChange3)
