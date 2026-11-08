--!strict
-- out00 of the 1st job room (931050040): a Demon Slayer or Avenger goes up to the Secret Plaza, a beginner picks a path again
local demon = require("lib/demon")
local story = require("lib/demon_story")

if demon.isTutorialDemon(user) then
	if not story.chooseFirstJob(user, user:speaker(demon.npc.ferdi)) then
		return
	end
end
user:warp(demon.field.secretPlaza)
