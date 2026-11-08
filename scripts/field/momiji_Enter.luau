--!strict
-- Momijigaoka (807000000), shared by the Sengoku classes: the Kanna marker repair, the Hayato branch
local kanna = require("lib/kanna")
local sengoku = require("lib/sengoku")

if sengoku.isHayato(user.job) then
	sengoku.hayato.momijigaokaEnter(user, field)
	return
end
kanna.ensureMarker(user)
