--!strict
-- Node 0 of East Sanctum (940001220): the Kaiser's power bursts out
local kaiser = require("lib/kaiser")
local story = require("lib/kaiser_story")

story.stop(user)
user:showDirectionEffect(story.awakeningEffect, 0, 0, 0)
user:delay(story.awakeningEffectMs)
story.think(user, {
	"Aaagh! This power... What is this power?!",
})
story.moveOn(user, kaiser.field.sanctum4)
