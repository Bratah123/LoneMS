--!strict
-- The Aran scenes (914090010-013, 914090100, 914090200, 914090201): each entry's type 2 moves the client on
local aran = require("lib/aran")

type Scene = {
	scene: (user: User) -> string,
	-- Where the scene's type 2 entry sends the client, used when the scene is missing
	next: number,
}

local function fixed(name: string): (user: User) -> string
	return function(_: User): string
		return aran.scenePath(name)
	end
end

local function byGender(base: string): (user: User) -> string
	return function(target: User): string
		return aran.genderScene(target, base)
	end
end

-- 914090000-007, the old job demo, are not listed and play nothing
local scenes: { [number]: Scene } = {
	[aran.field.scene0] = { scene = fixed("Scene0"), next = aran.field.scene1 },
	[aran.field.scene1] = { scene = byGender("Scene1"), next = aran.field.scene2 },
	[aran.field.scene2] = { scene = byGender("Scene2"), next = aran.field.scene3 },
	[aran.field.scene3] = { scene = fixed("Scene3"), next = aran.field.iceCave },
	[aran.field.handedPoleArmScene] = { scene = byGender("HandedPoleArm"), next = aran.field.rien },
	[aran.field.mahaScene] = { scene = fixed("Maha"), next = aran.field.rien },
	[aran.field.poleArmScene] = { scene = fixed("PoleArm"), next = aran.field.mirrorCave },
}

local entry = scenes[field.id]
if entry == nil then
	return
end
user:setDirectionMode(true)
user:setInGameDirectionMode(true)
if not user:showReservedEffect(entry.scene(user)) then
	user:setInGameDirectionMode(false)
	user:setDirectionMode(false)
	user:warp(entry.next)
end
