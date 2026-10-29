--!strict
-- The explorer 3rd job test: one Dimensional World per character, entered at
-- the Holy Stone. The clone comes from each field's own Map.wz gen
local advancement = require("lib/job_advancement")

local fields = { advancement.field.dimensionEntrance }
for branch = 1, 5 do
	table.insert(fields, advancement.field.dimensionEntrance + branch * 100)
end

return {
	fields = fields,
	returnField = advancement.field.chiefsResidence,
	-- Twenty minutes for the clone, then back to El Nath
	timeLimit = 20 * 60,
}