--!strict
local evolution = require("lib/evolving_system")

if not evolution.disguised(user) then
	user:message("The gatekeeper detected you. Return with an active disguise.")
	user:warp(user.fieldId, "sp")
end
