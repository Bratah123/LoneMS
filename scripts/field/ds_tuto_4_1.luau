--!strict
-- Node 0 of the Treatment Room (931050030): the Resistance talks about the stranger, then J takes the demon along
local demon = require("lib/demon")
local story = require("lib/demon_story")

local j = demon.npc.jTreatment
local jX, jY = -600, -20

story.balloon(user, "balloonMsg1/3", 2000, 1000)
story.talk(user, {
	{ player = true, text = "(I hear something...)" },
	{ speaker = j, text = "...I was going to come back after I discovered the Energy Conducting Device. It was like the one at the Power Plant, but this one was connected to an egg. While I was examining it, that person broke out of the egg, and defeated all the Black Wings. It was crazy." },
	{ speaker = demon.npc.claudineMeeting, text = "You know, J... If it were anyone else telling me this, I would laugh in their face. But this... What were the Black Wings doing? And who is this person?" },
	{ player = true, text = "(Are they talking about me?)" },
	{ speaker = j, text = "And those skills... I've never seen skills like that. So powerful... I think our guest is out of juice, but we should be careful." },
	{ speaker = demon.npc.elexMeeting, text = "Maybe this is one of their experiments? Think about Vita... And nobody really knows what the Black Wings are doing deep in the mines, right?" },
	{ speaker = demon.npc.belle, text = "That blasted madman Gelimer... We have to stop him!" },
	{ speaker = j, text = "...Hold on. I'll see if our new friend is awake yet." },
})
user:forcedInput("right")
user:delay(2000)
user:forcedInput("left")
local jObject = story.appear(field, j, jX, jY)
user:delay(30)
user:forcedInput("none")
story.npcBalloon(user, jObject, "balloonMsg1/3", 1500)
user:delay(1000)
story.talk(user, {
	{ speaker = j, text = "Ah, you're awake. How do you feel? Still tired?" },
	{ player = true, text = "Did...you save me?" },
	{ speaker = j, text = "Yeah. You were badly wounded... I couldn't just leave you with the Black Wings. Considering the circumstances, I think we're on the same side. We have plenty to talk about, so how about you take a walk with me?" },
	{ player = true, text = "(Interrogation...? Not sure yet... They're friendlier than those Black Wings, anyway.) Very well." },
})
demon.removeNpc(field, j)
story.moveOn(user, demon.field.secretPlaza1)
