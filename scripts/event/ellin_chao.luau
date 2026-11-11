--!strict
return {
	fields = { 300010420 },
	returnField = 300010410,
	timeLimit = 1200,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user.level < 95 or user:quest(31223).state == 0 then instance:finish() end
	end,
}
