--!strict
-- Near East Sanctum (940001200): after the dream, the walk to node 0
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.enter(user, field)
if not story.firstTime(user, "sanctum") then
	story.moveOn(user, kaiser.field.eastSanctum)
end
story.begin(user)
story.think(user, {
	"(What a strange dream... A Kaiser fighting the Specters alone, and Magnus...)",
	"(It felt so real. As if I had been there myself.)",
})
user:forcedInput("right")
