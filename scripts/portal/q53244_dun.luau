--!strict
-- The Desert of Dreams (260020620), portal newpirate_dun: Secret Rendezvous (53244) in a Black Barrier Cave of the user's own
local jett = require("lib/jett")

local rendezvous = user:quest(jett.quest.rendezvous)
if not jett.isJett(user) or rendezvous.state ~= jett.kStarted or user:quest(jett.quest.rendezvousRecord).record == jett.recordDone then
	user:message("A faint black barrier shimmers here, but nothing happens.")
	return
end
user:createInstance(jett.event.rendezvous, jett.field.rendezvousCave)
