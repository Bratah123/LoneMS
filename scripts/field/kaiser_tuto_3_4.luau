--!strict
-- Node 3 of Heliseum Outskirts (940001100): on to the trapped outskirts
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.stop(user)
story.think(user, {
	"Whoever is behind this, it ends today.",
})
story.moveOn(user, kaiser.field.heliseumOutskirts2)
