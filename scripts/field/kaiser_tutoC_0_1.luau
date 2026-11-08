--!strict
-- Node 0 of Near East Sanctum (940001200): fighting at the East Sanctum
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.stop(user)
story.think(user, {
	"What's that noise? It's coming from the #b#m400010000##k... Someone is fighting!",
})
story.moveOn(user, kaiser.field.eastSanctum)
