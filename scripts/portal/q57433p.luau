--!strict
-- El Nath (211000000) in99 and the Secret Place (807051100) out00: Fact or Fiction (57433)
local kanna = require("lib/kanna")

if portal.field.id == kanna.field.secretPlace then
	user:warp(kanna.field.elNath, kanna.elNathSecretPortal)
end
if not kanna.isKanna(user) or not kanna.isStarted(user, kanna.quest.factOrFiction) then
	user:message("The door is locked tight.")
	return
end
user:createInstance(kanna.event.secretPlace, kanna.field.secretPlace)
