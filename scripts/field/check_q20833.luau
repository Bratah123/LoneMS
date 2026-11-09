--!strict
-- The Tranquil Garden (130030104): the tiny bird led the way, so Tiny Bird (20833) completes
local tutorial = require("lib/cygnus_tutorial")

local quest = user:quest(tutorial.quest.tinyBird)
if quest.state ~= tutorial.kStarted then
	return
end
if quest.record ~= tutorial.gardenRecord then
	quest:setRecord(tutorial.gardenRecord)
end
quest:complete()
