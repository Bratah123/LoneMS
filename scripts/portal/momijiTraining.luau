--!strict
-- Momijigaoka (807000000), portal in00, shared by the Sengoku classes: the Training Dojos
local kanna = require("lib/kanna")
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")

-- Adaptation 1-3 (57404-57406) and the dojo each one hunts in
local dojos = {
	{ quest = kanna.quest.adaptation1, field = sengoku.field.trainingDojo1 },
	{ quest = kanna.quest.adaptation2, field = sengoku.field.trainingDojo2 },
	{ quest = kanna.quest.adaptation3, field = sengoku.field.trainingDojo3 },
}

if sengoku.isHayato(user.job) and hayatoStory.trainingDojo(user, portal) then
	return
end
if kanna.isKanna(user) then
	for _, dojo in dojos do
		if kanna.isStarted(user, dojo.quest) then
			user:createInstance(kanna.event.dojo, dojo.field)
		end
	end
end
user:warp(sengoku.field.trainingDojo1)
