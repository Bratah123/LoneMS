--!strict
-- Ereve (915000400), portal sec00: the knights hurrying to the Grand Pavilion
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isNewPhantom(user) then
	return
end
phantom.sceneOnce(user, "ereveKnights", {
	me("(Nobody looks twice at a knight in uniform. I could get used to this.)"),
})
