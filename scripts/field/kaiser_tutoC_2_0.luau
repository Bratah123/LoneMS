--!strict
-- East Sanctum (940001220): the walk to node 0, where the power wakes
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.enter(user, field)
if not story.firstTime(user, "awakening") then
	story.moveOn(user, kaiser.field.sanctum4)
end
story.begin(user)
story.think(user, {
	"(Huff... huff... There were so many of them. What is happening to me? My body is burning...)",
})
user:forcedInput("right")
