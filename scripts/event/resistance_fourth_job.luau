--!strict
-- Suspicious Cave Alley, the Laboratory Jail and the New Weapon lab of each Citizen class, for one user
local resistance = require("lib/resistance")

-- The entry is the class's cave, which createInstance names; every class's triple is listed
local fields: { number } = {}
for _, row in resistance.classes do
	table.insert(fields, row.cave)
	table.insert(fields, row.jail)
	table.insert(fields, row.lab)
end

return {
	fields = fields,
	returnField = resistance.field.securityLab3,
	timeLimit = resistance.fourthJobSeconds,
}
