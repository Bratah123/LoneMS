--!strict
-- Unfamiliar Hillside (807040000) and Momijigaoka Entrance (807040100), portal east00: up the hill to Momijigaoka
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")

if sengoku.isHayato(user.job) and hayatoStory.hillsidePortal(user, portal) then
	return
end
if portal.field.id == sengoku.field.momijigaokaEntrance then
	user:warp(sengoku.field.momijigaoka, sengoku.portal.momijigaokaWest)
end
user:warp(sengoku.field.momijigaokaEntrance, sengoku.portal.entranceWest)
