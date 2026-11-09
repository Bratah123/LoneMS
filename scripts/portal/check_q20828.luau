--!strict
-- Physical Training Yard (130030102) goal00, the flag at the end of Lesson 2 - Physical Training (20828)
local tutorial = require("lib/cygnus_tutorial")

local quest = user:quest(tutorial.quest.physicalTraining)
if quest.state ~= tutorial.kStarted or quest.record == tutorial.flagRecord then
	return
end
quest:setRecord(tutorial.flagRecord)
user:message("You touched the flag! Talk to Kimu to finish your physical training.")
