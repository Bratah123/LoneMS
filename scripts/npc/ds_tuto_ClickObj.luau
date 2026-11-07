--!strict
-- Burnt Remains 1 / 2 and the Shiny Pendant (2159328-2159330) in the burnt home (924020000): the search, then the pendant
local demon = require("lib/demon")
local story = require("lib/demon_story")

local player = { noEsc = true, playerSpeaks = true }

local step = demon.step(user, "home")
if user.fieldId ~= demon.field.childhoodHome then
	user:message("It's too far away to see clearly. I must get closer.")
	return
end
local expected = if step == "0" then demon.npc.burntRemains1 elseif step == "1" then demon.npc.burntRemains2 else demon.npc.shinyPendant
if npc.id ~= expected then
	user:message("I should look somewhere else first.")
	return
end
if step == "0" then
	npc:sayOk("#bMother! Where are you?!#k", player)
	demon.finishHelper(user, demon.quest.objectCheck0)
	demon.startHelper(user, demon.quest.objectCheck1)
	demon.setStep(user, "home", "1")
	return
end
if step == "1" then
	npc:sayOk("Damien! Answer me!", player)
	demon.finishHelper(user, demon.quest.objectCheck1)
	demon.startHelper(user, demon.quest.objectCheck2)
	demon.setStep(user, "home", "2")
	return
end
if step ~= "2" then
	return
end
story.begin(user)
story.balloon(user, "balloonMsg1/4", 1000, 1000)
npc:sayOk("#bThis is...#k", player)
story.screen(user, "pendant")
user:delay(4200)
npc:sayNext("#bMother... Damien...#k", player)
npc:sayOk("#b...#k", player)
story.balloon(user, "balloonMsg1/5", 2000, 2000)
story.balloon(user, "balloonMsg1/6", 2000, 2000)
demon.finishHelper(user, demon.quest.objectCheck2)
demon.setStep(user, "home", "3")
story.moveOn(user, demon.field.sceneChange2)
