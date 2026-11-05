--!strict
-- Edelstein Park 3 (310020200), portal in01: Claudine's corner of the park, from 22612 until 22614 ends
local story = require("lib/evan_story")

if story.isCompleted(user, story.quest.ladyOfMystery) and not story.isCompleted(user, story.quest.withMorePeople) then
	user:warp(story.field.parkCorner, "out00")
end
user:message("There is no one in that corner of the park.")
