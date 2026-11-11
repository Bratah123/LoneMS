--!strict
-- Golem's Temple Entrance (100040000), portal scr00: the door with the puppet on top (22556, 22559), the Hayato 57129
local story = require("lib/evan_story")
local hayatoStory = require("lib/hayato_story")

-- Chief Stan, who asked for 22556 and hears the report
local chiefStan = 1012003

if require("lib/luminous_story").ritualDoor(user) then
	return
end
if hayatoStory.golemTempleDoor(user) then
	return
end
if story.isStarted(user, story.quest.eliminateTheGolems) then
	user:warp(story.field.golemDollRoom, "out00")
end
if not story.isStarted(user, story.quest.chiefStansRequest) then
	return
end
local temple = user:quest(story.quest.golemTemple)
if temple.record == "" then
	temple:setRecord("1")
end
user:speaker(chiefStan):sayOk(`#bHmm, this puppet looks familiar. I better go report back to #p{chiefStan}#.`, { playerSpeaks = true })
