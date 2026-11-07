--!strict
-- Node 0 of Black Mage's Main Corridor 1 (927000020): Arkarium calls his guards, three Lyka for the betrayer
local demon = require("lib/demon")
local direction = require("lib/direction")
local story = require("lib/demon_story")

local arkarium = demon.npc.arkarium
local lykaY = 71
local lykaX = { 450, 400, 350 }
local arkariumX, arkariumY = 500, 50

user:oneTimeAction(371)
story.sound(user, "31121001")
user:showDirectionEffect("Skill/3112.img/skill/31121001/effect", 0, 340, 71)
story.teleportAway(user, field, arkarium)
user:delay(870)
story.appear(field, arkarium, arkariumX, arkariumY)
story.talk(user, {
	{ speaker = arkarium, text = "You disappoint me! You don't even understand the Black Mage's true goal. Guards! Eliminate the betrayer!" },
})
user:forcedInput("none")
direction.finish(user)
user:progressMessage("Eliminate all guards.")
if demon.step(user, "guards") == "0" and field:mobCount(demon.mob.lyka) == 0 then
	demon.setStep(user, "guards", "1")
	story.sound(user, "summonGuard")
	for _, x in lykaX do
		field:spawnMobs(demon.mob.lyka, x, lykaY)
	end
end
demon.startHelper(user, demon.quest.defeatTheGuards)
user:showReservedEffect(story.scene("Scene4"))
