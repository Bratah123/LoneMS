--!strict
-- The Temple of Time memory step that ends In Search of Lost Memories
local templeOfTime = {}

-- Memory Keeper (3507) completes only when QuestEx 7081 is exactly "1"
templeOfTime.memoryRecord = { quest = 7081, done = "1" }

function templeOfTime.restoreMemory(user: User)
	user:quest(templeOfTime.memoryRecord.quest):setRecord(templeOfTime.memoryRecord.done)
end

return templeOfTime
