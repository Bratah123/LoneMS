--!strict
-- Node 0 of Heliseum Outskirts (940001100): no guards on the road
local story = require("lib/kaiser_story")

story.stop(user)
story.think(user, {
	"(Heliseum, the capital of Nova... and not a single guard on the road.)",
})
user:forcedInput("right")
