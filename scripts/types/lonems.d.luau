type DialogOptions = {
    noEsc: boolean?,
    playerSpeaks: boolean?,
    flip: boolean?,
    boxChat: boolean?,
    color: number?,
}

declare class Field
    fieldLimit: number
    forcedReturn: number
    id: number
    name: string
    returnMap: number
    town: boolean
end

declare class Item
    count: number
    id: number
    name: string
    position: number
end

declare class Npc
    id: number
    function askAccept(self, text: string, options: DialogOptions?): boolean
    function askMenu(self, text: string, choices: {string}, options: DialogOptions?): number
    function askMenuText(self, text: string, options: DialogOptions?): number
    function askNumber(self, text: string, default: number, min: number, max: number): number
    function askText(self, text: string, defaultText: string, minLength: number, maxLength: number): string
    function askYesNo(self, text: string, options: DialogOptions?): boolean
    function sayNext(self, text: string, options: DialogOptions?): ()
    function sayNextPrev(self, text: string, options: DialogOptions?): ()
    function sayOk(self, text: string, options: DialogOptions?): ()
    function sayPrev(self, text: string, options: DialogOptions?): ()
    function speaker(self, templateId: number): Npc
end

declare class Portal
    field: Field
    id: number
    name: string
    script: string
    targetField: number
    targetName: string
    type: number
    x: number
    y: number
end

declare class Quest
    id: number
    name: string
    record: string
    state: number
    function getEx(self, key: string): string
end

declare class Reactor
    action: string
    id: number
    name: string
    quest: number
end

declare class User
    accountId: number
    ap: number
    dex: number
    exp: number
    face: number
    fame: number
    field: Field
    fieldId: number
    gender: number
    hair: number
    hp: number
    id: number
    int: number
    job: number
    level: number
    luk: number
    maxHp: number
    maxMp: number
    money: number
    mp: number
    name: string
    skin: number
    sp: number
    str: number
    subJob: number
    function freeSlots(self, inventoryType: number): number
    function gainAp(self, amount: number): boolean
    function gainDex(self, amount: number): boolean
    function gainExp(self, amount: number, showMessage: boolean?): boolean
    function gainFame(self, amount: number, showMessage: boolean?): boolean
    function gainHp(self, amount: number): ()
    function gainInt(self, amount: number): boolean
    function gainLuk(self, amount: number): boolean
    function gainMaxHp(self, amount: number): boolean
    function gainMaxMp(self, amount: number): boolean
    function gainMoney(self, amount: number, showMessage: boolean?): boolean
    function gainMp(self, amount: number): ()
    function gainSp(self, amount: number, showMessage: boolean?): boolean
    function gainStr(self, amount: number): boolean
    function hasItem(self, itemId: number, count: number?): boolean
    function itemCount(self, itemId: number): number
    function questEx(self, questId: number, key: string): string
    function questState(self, questId: number): number
    function setFace(self, face: number): boolean
    function setHair(self, hair: number): boolean
    function setJob(self, job: number): boolean
    function setLevel(self, level: number): boolean
    function setSkin(self, skin: number): boolean
    function skillLevel(self, skillId: number): number
    function warp(self, fieldId: number, portal: (number | string)?): never
end

declare function log(message: string): ()
