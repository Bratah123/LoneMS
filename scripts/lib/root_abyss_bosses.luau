--!strict
local boss = require("lib/boss")
local rootAbyss = require("lib/root_abyss")

local bosses = {}

local libs: { rootAbyss.BossLib } = {
	require("lib/vellum") :: any,
	require("lib/von_bon") :: any,
	require("lib/crimson_queen") :: any,
	require("lib/pierre") :: any,
}

bosses.libs = libs

function bosses.byField(fieldId: number): (rootAbyss.BossLib?, boss.Mode?)
	for _, lib in libs do
		local mode = rootAbyss.modeOf(lib, fieldId)
		if mode ~= nil then
			return lib, mode
		end
	end
	return nil, nil
end

return bosses
