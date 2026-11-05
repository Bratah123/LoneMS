--!strict
-- Hiver's trap of Into the Mine (22611): the Power Plant Lobby full of Black Wing Henchmen and the room past it
local story = require("lib/evan_story")

return {
	fields = { story.field.mineTrap, story.field.mineTrapEnd },
	returnField = story.field.mineEntrance,
	-- Ten minutes for the Henchmen and the Lady of Mystery, then back to the Mine Entrance
	timeLimit = 10 * 60,
}
