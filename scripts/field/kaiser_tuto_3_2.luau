--!strict
-- Node 1 of Heliseum Outskirts (940001100): signs of a battle
local story = require("lib/kaiser_story")

story.stop(user)
story.think(user, {
	"(Scorched ground... There was fighting here, and not long ago.)",
})
user:forcedInput("right")
