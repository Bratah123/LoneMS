--!strict
-- Scene Change 3 (552000062): voices in the dark, Kyrin's face as the Jett wakes, then the Nautilus Bunkroom
local tutorial = require("lib/jett_tutorial")

-- The voices come from around the hidden avatar, not over it
local voices = {
	areTheyDead = { x = -140, y = -160 },
	barelySurvived = { x = 150, y = -110 },
	notOneOfUs = { x = -60, y = -40 },
}

if not tutorial.isTutorialJett(user) then
	return
end
local me = tutorial.me
local image = tutorial.balloonImage
tutorial.beginWalk(user)
user:setVanish(true)
tutorial.balloon(user, image.areTheyDead, voices.areTheyDead.x, voices.areTheyDead.y)
tutorial.talk(user, { me("(.......)") })
tutorial.balloon(user, image.barelySurvived, voices.barelySurvived.x, voices.barelySurvived.y)
tutorial.balloon(user, image.notOneOfUs, voices.notOneOfUs.x, voices.notOneOfUs.y)
tutorial.talk(user, {
	me("(Ugh... where... am I?)"),
	tutorial.by(tutorial.npc.bunkroomBlackBark, "I don't know a spaceship from a barnacle, but anybody that can survive that kinda fall and still have a thirst for treasure is good in my book."),
	me("(Who... are these voices? #bBurke#k... my core...)"),
})
tutorial.screen(user, "wakeup2")
user:delay(tutorial.screenMs.wakeup2)
user:setVanish(false)
tutorial.moveOn(user, tutorial.field.nautilusBunkroom)
