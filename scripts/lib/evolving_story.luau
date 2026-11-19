--!strict
local direction = require("lib/direction")
local evolution = require("lib/evolving_system")

type Scene = {
	field: number,
	quest: number,
	camera: number?,
	lines: { direction.Line },
	nextField: number,
}

local plaza = 310010000
local scenes: { Scene } = {
	{
		field = 957020001, quest = 1801, camera = 9075005,
		lines = {
			{ speaker = 9075005, text = "Lotus! What have you done to him, Gelimer?" },
			{ speaker = 9075004, text = "Your brother is the heart of my experiment. You should never have come down here." },
		},
		nextField = 957020002,
	},
	{
		field = 957020002, quest = 1801,
		lines = {
			{ speaker = 9075002, text = "Lotus, wake up! Please, look at me!" },
			{ speaker = 9075004, text = "You can't reach him now. The transfer is already complete." },
		},
		nextField = 957020003,
	},
	{
		field = 957020003, quest = 1801,
		lines = {
			{ speaker = 2151003, text = "Checky found Orchid in the laboratory. She was unconscious, and Lotus was gone." },
			{ speaker = 2151003, text = "Come back to the plaza. We need to decide what to do about Gelimer's machine." },
		},
		nextField = plaza,
	},
	{
		field = 957020005, quest = 1846, camera = 9075301,
		lines = {
			{ speaker = 9075300, text = "Lotus? I knew I'd find you here." },
			{ speaker = 9075301, text = "Identity unrecognized. I am ESS, the Evolution System assistant." },
			{ speaker = 9075300, text = "He even stole your face...!" },
		},
		nextField = 957020006,
	},
	{
		field = 957020004, quest = 1846, camera = 9075306,
		lines = {
			{ speaker = 9075304, text = "Orchid made it back to the hideout. Whatever she saw in that lab shook her." },
			{ speaker = 9075306, text = "It looked like him. But it wasn't him." },
		},
		nextField = plaza,
	},
	{
		field = 957020006, quest = 1846, camera = 9075302,
		lines = {
			{ speaker = 9075302, text = "Orchid..." },
			{ speaker = 9075300, text = "I'll find the real you. I promise." },
		},
		nextField = 957020004,
	},
}

local story = {}

function story.play(user: User, index: number)
	local scene = scenes[index]
	if user.fieldId ~= scene.field then
		return
	end
	if user:questState(scene.quest) ~= 1 then
		user:warp(if scene.quest == 1801 then plaza else evolution.lab)
	end
	direction.begin(user, { lock = false, blackFrame = true })
	if scene.camera ~= nil then
		user:showNpc(scene.camera, true)
		user:cameraOnNpc(scene.camera)
	end
	direction.talk(user, scene.lines)
	direction.finish(user)
	if index == 3 then
		user:quest(1801):setRecord("end")
	elseif index == 5 then
		user:quest(1846):setEx("1", "1")
	end
	user:warp(scene.nextField)
end

return story
