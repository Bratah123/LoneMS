--!strict
-- Wrecked Airship 1 (552000030): the Jett comes to by the wreck and finds the core gone, once
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

-- How long the Jett lies on the sand before getting up
local lyingMs = 1500

if not tutorial.isTutorialJett(user) or tutorial.hasDone(user, tutorial.wreckKey) then
	return
end
local me = tutorial.me
local image = tutorial.balloonImage
tutorial.beginWalk(user)
user:forcedInput("down")
user:delay(lyingMs)
user:forcedInput("none")
tutorial.balloon(user, image.theAirship)
tutorial.talk(user, {
	me("(The ship is a wreck!)"),
	me("(Wha-what happened? #bBurke#k and I took off, those guards were scorching our backsides with their batteries...)"),
	me("(The emergency lights came on and everything started shaking. Musta ruptured our photon lines and caused a backlash wormhole! Can't believe I made it out alive... Where's #bBurke#k?)"),
})
tutorial.balloon(user, image.thatsStrange)
tutorial.balloon(user, image.feelSoWeak)
tutorial.talk(user, { me("Wh-where... where is...") })
tutorial.balloon(user, image.theCore)
tutorial.balloon(user, image.theCoreIsGone)
tutorial.talk(user, { me("(I must've dropped it when we crashed! I've gotta find it!)") })
tutorial.balloon(user, image.fallenNearHere)
tutorial.markDone(user, tutorial.wreckKey)
direction.finish(user)
