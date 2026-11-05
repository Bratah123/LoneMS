--!strict
-- Camila (1013201), Golem's Temple Entrance (910600000): Kidnapping of Camila (22557) ends with her rescue
local story = require("lib/evan_story")

if not story.isStarted(user, story.quest.kidnappingOfCamila) then
	npc:sayOk("I'm all right now. I'm going back to #m100000000#.")
	return
end
if user.field:mobCount(story.mob.enragedGolem) > 0 then
	npc:sayOk("H-help! That Golem won't let me go! Please, defeat it first!")
	return
end
npc:sayNext("Evan? Is that you? You came all the way here to save me?")
npc:sayNextPrev("That Golem was so scary... It grabbed me while I was picking strawberries and wouldn't let go.")
if not npc:askYesNo("Can we go back to #m100000000# now? Chief Stan must be worried sick.") then
	npc:sayOk("Please don't leave me here alone...")
	return
end
user:quest(story.quest.golemTemple):setRecord("2")
user:warp(story.field.henesys)
