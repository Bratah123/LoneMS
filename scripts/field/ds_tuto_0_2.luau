--!strict
-- Node 0 of Temple of Time Corridor 1 (927000000): the letter to the Heroes, then Mastema leaves
local demon = require("lib/demon")
local story = require("lib/demon_story")

local mastema = demon.npc.mastemaHenchman
local mastemaTeleportMs = 720

story.talk(user, {
	{ speaker = mastema, text = "...Are you okay? You seem different... Yeah, you are. You used to scold me when I asked you such things, but now... Hey, you don't look so good. Did something happen? Are you hurt?" },
	{ player = true, text = "...Tell me, #p2151009#. Who do you serve? Is it me, or the Black Mage?" },
	{ speaker = mastema, text = "W-what? Why would you ask me such a-" },
	{ player = true, text = "Answer me!" },
	{ speaker = mastema, text = "Well... Um... I am loyal to the Black Mage, of course... But the day you saved my life, I pledged myself to you. I go where you go. Does, um, does that answer your question?" },
	{ player = true, text = "Yes. I have a favor to ask of you, then." },
	{ player = true, text = "Give this letter to the #rHeroes#k." },
	{ speaker = mastema, text = "Do what?! Why... What are you thinking? After everything that's happened, you want to make things worse? If anyone finds out you're trying to contact the Heroes, you're finished as a Commander!" },
	{ player = true, text = "I am already finished as a Commander." },
	{ speaker = mastema, text = "Wait... Are you betraying the Black Mage? But, you're the most loyal of his Commanders! You practically GAVE him the Temple of Time! We have everything... Why are you doing this?" },
	{ player = true, text = "There's no time to explain! If you are truly loyal to me, you will do as I ask. If not..." },
	{ speaker = mastema, text = "No! No... I'll do it. I'm just...worried about you." },
	{ player = true, text = "......" },
	{ speaker = mastema, text = "I mean, what about your family? Won't they be in dan-" },
	{ player = true, text = "SILENCE! Do not say another word about my family..." },
	{ speaker = mastema, text = "...What? Did... Did something happen to them already...?" },
	{ player = true, text = "......" },
	{ speaker = mastema, text = "I see... You've always been the quiet type, but silence sometimes speaks for itself." },
	{ speaker = mastema, text = "Very well. I swear to you, on my very life, that I will deliver this letter to the Heroes." },
	{ player = true, text = "Thank you. I am sorry to ask such a thing of you, #p2151009#..." },
	{ speaker = mastema, text = "Don't be sorry. I owe you my life, after all. In fact, I...I really appreciate your trust." },
	{ speaker = mastema, text = "Okay...I'm going. Whatever it is you're doing...good luck." },
})
story.npcAction(field, mastema, "teleportation")
user:delay(mastemaTeleportMs)
demon.removeNpc(field, mastema)
story.talk(user, {
	{ player = true, text = "(Your loyalty means so much to me, #p2151009#. Thank you.)" },
})
user:forcedInput("right")
