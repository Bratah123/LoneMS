--!strict
-- In-game direction scenes: lock the player, play LP 640 steps, release
local direction = {}

export type SceneOptions = {
	-- The letterbox frame of LP 600
	blackFrame: boolean?,
	frameArg: number?,
	-- False keeps the UI and keys (LP 599) unlocked during the scene
	lock: boolean?,
}

export type Line = {
	text: string,
	-- An Npc.wz id; the portrait comes from it, the NPC need not stand here
	speaker: number?,
	-- The player's own avatar speaks
	player: boolean?,
}

-- Locks the UI and keys, then turns the in-game direction mode on
-- The LP 599 lock destroys open windows and closes any dialog: talk with lock = false
function direction.begin(user: User, options: SceneOptions?)
	local scene: SceneOptions = options or {}
	if scene.lock ~= false then
		user:setDirectionMode(true, 0)
	end
	user:setInGameDirectionMode(true, {
		blackFrame = scene.blackFrame,
		frameArg = scene.frameArg,
	})
end

-- Puts the camera back on the player, then ends the mode and the lock. Warp only after this
function direction.finish(user: User, unlockDelayMs: number?)
	user:cameraOnUser()
	user:setInGameDirectionMode(false)
	user:setDirectionMode(false, unlockDelayMs or 0)
end

-- Holds the input until a node; end the script, the node's EventQ goes on
function direction.walkTo(user: User, input: string)
	user:forcedInput(input)
end

-- Moves the camera, then waits until it arrives
function direction.cameraTo(user: User, x: number, y: number, speed: number)
	local ms = user:cameraMove(x, y, speed)
	if ms > 0 then
		user:delay(ms)
	end
end

-- Moves the camera back to the player, then waits until it arrives
function direction.cameraHome(user: User, speed: number)
	local ms = user:cameraBack(speed)
	if ms > 0 then
		user:delay(ms)
	end
end

-- Shows the lines as one dialog, Next on each page and End on the last
function direction.talk(user: User, lines: { Line })
	for index, line in lines do
		local speaker = user:speaker(line.speaker or 0)
		local options = { noEsc = true, playerSpeaks = line.player }
		if index < #lines then
			speaker:sayNext(line.text, options)
		else
			speaker:sayOk(line.text, options)
		end
	end
end

-- The balloon images center on their origin; at 0 they cover the body, not the head
local balloonY = -100

-- A speech balloon image over the player, for durationMs
function direction.balloon(user: User, path: string, durationMs: number, x: number?, y: number?)
	user:showDirectionEffect(path, durationMs, x or 0, y or balloonY)
end

-- The same over a field NPC, by the object id field:spawnNpc returned
function direction.npcBalloon(user: User, npcObjectId: number, path: string, durationMs: number, x: number?, y: number?)
	user:showDirectionEffect(path, durationMs, x or 0, y or balloonY, { npc = npcObjectId })
end

return direction
