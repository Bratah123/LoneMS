--!strict
-- Node 2 of Heliseum Outskirts (940001100): the Specters are near
local story = require("lib/kaiser_story")

story.stop(user)
story.think(user, {
	"(I can feel them. Dozens of Specters, just ahead.)",
})
user:forcedInput("right")
