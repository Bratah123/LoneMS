--!strict
-- Momijigaoka (807000000), shared by the Sengoku classes: the Kanna marker repair, the Hayato branch
local kanna = require("lib/kanna")
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")

if sengoku.isHayato(user.job) then
	hayatoStory.momijigaokaEnter(user, field)
	return
end
kanna.ensureMarker(user)
