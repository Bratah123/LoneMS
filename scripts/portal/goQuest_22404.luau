--!strict
-- Zoo (230000003), portal out02, the Orange Mushroom house: Kenta's Sea of Silence for Making a Saddle (22404)
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.makingASaddle) then
	user:warp(story.field.seaOfSilence)
end
user:message("Uhm, excuse me? What are you doing? You're not allowed in the animal exhibits.")
