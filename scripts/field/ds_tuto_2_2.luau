--!strict
-- Black Mage's Main Corridor 2 (927000070): the duel with Arkarium, Ctrl taps to block, then the gate opens
local demon = require("lib/demon")
local story = require("lib/demon_story")

local arkarium = demon.npc.arkarium
local arkariumSpeaker = demon.npc.arkariumSpeaker
-- The client's duel act of the Ctrl pattern
local duelPatternAct = 4

story.enter(user, field, demon.event.past)
demon.finishHelper(user, demon.quest.defeatTheGuards)
story.forgetLykaSkills(user)
local opponent = story.appear(field, arkarium, 500, 50)
story.begin(user)
user:forcedInput("right")
user:delay(30)
user:forcedInput("none")
story.talk(user, {
	{ speaker = arkariumSpeaker, text = "You are rather powerful, aren't you? I think it's time we settled which of us is stronger. I've always wanted to test my magic against your Demon Fury. Of course, I know who will be victorious!" },
})
user:progressMessage("Press the Control key rapidly to block Arkarium's attack and counterattack.")
user:showDirectionEffect(story.effect("guide1/0"), 5010, 150, -300)
field:npcAction(opponent, "alert")
user:showDirectionEffect(story.effect("arkyrimAttack"), 0, 0, -7, { npc = opponent })
user:delay(2010)
story.sound(user, "arkAttack0")
story.tapControl(user, duelPatternAct)
user:fadeInOut(600, 1500, 600, 150)
story.balloon(user, "balloonMsg1/9", 2000)
user:oneTimeAction(376)
user:showDirectionEffect("Skill/3112.img/skill/31121000/effect", 0, 389, 83)
story.sound(user, "31121000")
user:delay(900)
story.npcBalloon(user, opponent, "balloonMsg1/4", 1000)
story.sound(user, "31121000")
story.teleportAway(user, field, arkarium)
opponent = story.appear(field, arkarium, 620, 50)
user:delay(1000)
story.talk(user, {
	{ speaker = arkarium, text = "You're stronger than I expected! How amusing!" },
})
field:npcAction(opponent, "resolve")
story.npcBalloon(user, opponent, "balloonMsg1/10", 2000)
user:delay(1500)
story.balloon(user, "balloonMsg1/11", 2000, 1500)
user:showDirectionEffect("Skill/3112.img/skill/31121005/effect", 0, 389, 71, { z = 1 })
user:showDirectionEffect("Skill/3112.img/skill/31121005/effect0", 0, 389, 71, { z = -1 })
story.sound(user, "31121005")
user:oneTimeAction(370)
user:delay(1980)
user:showDirectionEffect(story.effect("gateOpen/0"), 2100, 918, -195)
user:showDirectionEffect(story.effect("gateLight/0"), 2100, 926, -390)
user:showDirectionEffect(story.effect("gateStair/0"), 2100, 879, 30, { z = 1 })
story.sound(user, "openGate")
user:delay(1950)
demon.startHelper(user, demon.quest.objectCheck3)
story.npcBalloon(user, opponent, "balloonMsg0/0", 2000)
user:delay(1200)
story.talk(user, {
	{ speaker = arkariumSpeaker, text = "Ah! It seems the Black Mage wishes to see you after all. It's a shame we cannot finish our little contest, but as always, I defer to my master. I believe I'll pay those so-called 'Heroes' a visit..." },
	{ speaker = arkariumSpeaker, text = "As for you, #h0# I don't expect I'll see you again. Enjoy the oblivion granted to you from the Black Mage himself! Ha ha ha!" },
})
story.teleportAway(user, field, arkarium)
story.balloon(user, "balloonMsg2/2", 2000)
user:forcedInput("right")
