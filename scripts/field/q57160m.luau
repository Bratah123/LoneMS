--!strict
-- Honnou-ji Temple (807050503 / 807050504) and its aftermath (807050505), shared with Hayato: Kanna's Takigawa of 57456
local hayatoAdvancement = require("lib/hayato_advancement")
local kannaJob = require("lib/kanna_advancement")

if kannaJob.isHayato(user) and hayatoAdvancement.temple(user, field) then
	return
end
if not kannaJob.isKanna(user) then
	return
end
if field.id == kannaJob.field.templeAftermath then
	kannaJob.templeAftermath(user, field)
	return
end
kannaJob.spawnTakigawa(user, field)
