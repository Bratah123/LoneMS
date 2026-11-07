--!strict
-- Arkarium (2159309) in Black Mage's Main Corridor 1 (927000020): with every guard down, the duel next
local demon = require("lib/demon")
local story = require("lib/demon_story")

if user.fieldId == demon.field.mainCorridor1 and demon.step(user, "guards") == "1" and user.field:mobCount(demon.mob.lyka) == 0 then
	story.finishGuards(user)
end
npc:sayOk("Stay back, if you know what's good for you.")
