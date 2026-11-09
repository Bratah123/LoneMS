--!strict
-- Spiritual Wellspring (807050300), shared with Hayato: Kanna's Yokai Sage of Shadow of Chaos (57445)
local hayatoAdvancement = require("lib/hayato_advancement")
local kannaJob = require("lib/kanna_advancement")

if kannaJob.isHayato(user) and hayatoAdvancement.wellspring(user, field) then
	return
end
if kannaJob.isKanna(user) then
	kannaJob.spawnYokaiSage(user, field)
end
