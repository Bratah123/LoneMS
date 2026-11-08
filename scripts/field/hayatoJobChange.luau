--!strict
-- Unfamiliar Hillside (807040000), shared by the Sengoku classes: a new Kanna wakes up at level 10 as job 4200
local sengoku = require("lib/sengoku")
local story = require("lib/kanna_story")

if sengoku.isHayato(user.job) then
	sengoku.hayato.jobChange(user, field)
	return
end
if sengoku.isKanna(user.job) then
	story.wakeUp(user)
end
