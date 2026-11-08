--!strict
-- Honnou-ji Alleyway (807100102), portal out00: on to the Temple Rear inside the prologue copy
local kanna = require("lib/kanna")

if user.job ~= kanna.job.kannaJr then
	user:message("The way into the temple is blocked.")
	return
end
user:warp(kanna.field.templeRear)
