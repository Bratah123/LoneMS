--!strict
-- Mine Entrance (310040200), portal east00: Hiver's trap while Into the Mine (22611) is open, else only a worn Black Wings Hat passes
local story = require("lib/evan_story")
local resistance = require("lib/resistance")

if story.isStarted(user, story.quest.intoTheMine) and user:quest(story.quest.mineTrap).record ~= "1" then
	user:createInstance(story.event.mineTrap, story.field.mineTrap)
end
if not user:isWearing(resistance.item.blackWingsHat) then
	user:message("The gatekeepers stop you. Only members of the Black Wings may enter the Mine.")
	return
end
user:warp(resistance.field.powerPlantLobby, "west00")
