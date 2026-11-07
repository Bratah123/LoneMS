--!strict
-- ds_tuto_enter in Black Mage's Main Corridor 1 (927000020): Arkarium mocks the betrayer and steps aside
local demon = require("lib/demon")
local story = require("lib/demon_story")

local arkarium = demon.npc.arkarium
local field = user.field
-- Where Arkarium reappears behind the commander
local behindX, behindY = 180, 50

if demon.step(user, "guards") ~= "0" or field:findNpc(arkarium) == 0 then
	return
end
demon.finishHelper(user, demon.quest.objectCheck4)
story.begin(user)
user:forcedInput("right")
user:delay(10)
user:forcedInput("none")
story.talk(user, {
	{ speaker = arkarium, text = "Oh, look, it's #h0#? How was your trip? I hope it was worth disobeying your orders. And how was your family? Are they looking well? Heh heh heh..." },
	{ player = true, text = "...I don't have time for you, #r#p2159309##k. Move, or I will MAKE you move." },
	{ speaker = arkarium, text = "Tsk, tsk... Leaving without approval, disobeying orders... And that rebellious look... No, I don't think I'll allow you to see the Black Mage." },
})
story.balloon(user, "balloonMsg1/14", 2000)
user:oneTimeAction(332)
story.sound(user, "31111003")
user:showDirectionEffect("Skill/3111.img/skill/31111003/effect", 0, 0, 0)
story.teleportAway(user, field, arkarium)
user:delay(1200)
story.appear(field, arkarium, behindX, behindY)
user:delay(360)
story.talk(user, {
	{ speaker = arkarium, text = "Really? This is treason, you know! Are you really so weak that losing your family drives you to this? Pathetic!" },
})
story.balloon(user, "balloonMsg1/15", 2000)
user:forcedInput("left")
