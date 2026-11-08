--!strict
-- Heliseum Outskirts (940001100): the walk past nodes 0-3 toward Heliseum
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.enter(user, field)
if not story.firstTime(user, "outskirts") then
	story.moveOn(user, kaiser.field.heliseumOutskirts2)
end
story.begin(user)
story.think(user, {
	"(The Specters came from the direction of #b#m940001160##k. Whoever leads them must be there.)",
})
user:forcedInput("right")
