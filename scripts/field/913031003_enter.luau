--!strict
-- The Grave of a Wrecked Ship (913031003), every entry: the dark place until QR 20891 is set, Ereve once 20891 is done
local cygnus = require("lib/cygnus_advancement")

local darkPlace = user:quest(cygnus.quest.darkPlace)
if darkPlace.state == cygnus.kStarted and darkPlace.record ~= cygnus.darkPlaceRecord then
	user:warp(cygnus.field.darkPlace)
end
if darkPlace.state == cygnus.kCompleted then
	user:warp(cygnus.field.ereve)
end
