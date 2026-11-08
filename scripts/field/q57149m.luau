--!strict
-- Spiritual Wellspring (807050300), shared with Hayato: Kanna's Yokai Sage of Shadow of Chaos (57445)
local kannaJob = require("lib/kanna_advancement")

if kannaJob.isHayato(user) and kannaJob.hayato.wellspring(user, field) then
	return
end
if kannaJob.isKanna(user) then
	kannaJob.spawnYokaiSage(user, field)
end
