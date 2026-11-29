--!strict
local luminous = require("lib/luminous")
if require("lib/black_heaven").portal(user, portal) then
	return
end
if user.fieldId == luminous.field.yard then
	user:warp(luminous.field.ellinia)
else
	user:warp(luminous.field.yard)
end
