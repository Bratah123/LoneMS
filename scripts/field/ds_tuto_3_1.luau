--!strict
-- Extraction Room 2 (931050020): two Black Wings guards fall to the commander, then J finds the weakened demon
local demon = require("lib/demon")
local story = require("lib/demon_story")

local guard1 = demon.npc.guard1
local guard2 = demon.npc.guard2
local j = demon.npc.jExtraction

story.enter(user, field, demon.event.present)
story.begin(user)
local guard1Object = story.appear(field, guard1, 175, 0)
local guard2Object = story.appear(field, guard2, 300, 0)
local jObject = story.appear(field, j, 600, 0)
field:npcAction(guard1Object, "panic")
field:npcAction(guard2Object, "panic")
story.npcBalloon(user, jObject, "balloonMsg1/3", 1500)
story.npcBalloon(user, guard1Object, "balloonMsg1/3", 1500)
story.npcBalloon(user, guard2Object, "balloonMsg1/3", 1500)
story.balloon(user, "balloonMsg2/0", 1500, 1500)
user:forcedInput("none")
story.talk(user, {
	{ speaker = guard1, text = "W-what is that?" },
})
story.balloon(user, "balloonMsg2/1", 2000, 900)
story.talk(user, {
	{ player = true, text = "(What's going on? My Fury is...nearly gone! And what is this thing? Did it take my power...?)" },
	{ speaker = guard2, text = "T-this can't be happening...!" },
	{ player = true, text = "What did you do to me? This energy...is it the Black Mage's energy?" },
	{ speaker = guard1, text = "We need to capture that one before the interrogation..." },
})
story.balloon(user, "balloonMsg1/16", 2000, 1500)
user:fadeInOut(600, 1500, 600, 150)
user:oneTimeAction(372)
user:showDirectionEffect("Skill/3112.img/skill/31121006/effect", 0, 0, 0)
story.sound(user, "31121006")
user:showReservedEffect(story.scene("Scene3"))
user:delay(900)
story.balloon(user, "balloonMsg1/17", 2000, 900)
story.sound(user, "31121006h")
field:npcAction(guard1Object, "die")
field:npcAction(guard2Object, "die")
user:delay(990)
demon.removeNpc(field, guard1)
demon.removeNpc(field, guard2)
story.balloon(user, "balloonMsg0/13", 2000)
story.talk(user, {
	{ speaker = j, text = "(Who is that? I've never seen such a powerful skill...)" },
})
user:delay(1500)
story.talk(user, {
	{ player = true, text = "(Ugh... I wasted too much power fighting them. Where am I? If nothing else, I know I need to get out of here.)" },
})
user:forcedInput("right")
user:delay(990)
user:forcedInput("none")
story.balloon(user, "balloonMsg1/12", 2000)
story.npcBalloon(user, jObject, "balloonMsg1/4", 2000)
user:delay(1200)
field:npcMove(jObject, "left", 150, 100)
story.talk(user, {
	{ player = true, text = "(No... I'm...losing consciousness. If they find me now...!)" },
	{ speaker = j, text = "Wait, calm down. I'm not your enemy. Who are you? And how did you end up in a place like this?" },
	{ player = true, text = "(He doesn't feel evil...)\r\nStay back!" },
	{ speaker = j, text = "C'mon... Look at you. You need help, and you need it now. Do you realize what they were doing? That machine next to you is an Energy Conducting Device... The Black Wings were draining your power." },
	{ player = true, text = "(An Energy Conducting Device? This machine? And who are the Black Wings? None of this makes any sense...)" },
})
story.balloon(user, "balloonMsg0/13", 2000, 1500)
story.talk(user, {
	{ player = true, text = "Who are you? And...*cough* How do you know about these things?" },
	{ speaker = j, text = "I'm J, an agent in the Resistance. We're working against the Black Wings. I don't know who you are, but I wouldn't take advantage of you in your state. Let me help you." },
	{ player = true, text = "No... I have...no energy..." },
})
user:oneTimeAction(379)
user:showDirectionEffect(story.effect(if user.gender == 1 then "fallFemale" else "fallMale"), 0, 0, 0)
user:delay(600)
story.npcBalloon(user, jObject, "balloonMsg1/13", 2000)
user:delay(1500)
demon.removeNpc(field, j)
story.moveOn(user, demon.field.treatmentRoom)
