#ifndef LONEMS_NET_OPCODES_H_
#define LONEMS_NET_OPCODES_H_

#include <cstdint>
#include <string_view>

namespace lonems::net {

inline constexpr int32_t kUnknownOpcode = -999;

namespace opcode {

enum class Client : int32_t {
  // Not found in the v162.4 IDB yet.
  kUseAuthServer = kUnknownOpcode,
  // Not found in the v162.4 IDB yet.
  kSelectWorld = kUnknownOpcode,
  // Not found in the v162.4 IDB yet.
  kExceptionLog = kUnknownOpcode,
  // sub_13111A0; meaning unknown.
  kUnknown3 = 3,
  // sub_13127E0; meaning unknown.
  kUnknown7 = 7,
  // CLogin_Init 0x9D8E90; meaning unknown.
  kUnknownLogin26 = 26,
  // CLogin_SendCheckUserLimitPacket 0x9D15B0, COutPacket at 0x9D15FB.
  kCheckUserLimit = 30,
  // CLogin_SendConfirmEULAPacket 0x9D1C00; named after its sender.
  kLoginSendConfirmEULACancelPacket = 31,
  // CLogin_SendSetGenderPacket 0x9D1D10.
  kSetGender = 32,
  // CLogin::OnCheckPasswordResult 0x9DD2B0, CLogin_OnCheckPinCodeResult.
  kCheckPinCode = 33,
  // CLogin_OnCheckPinCodeResult 0x9DB3B0, case 1 (register a PIN).
  kUpdatePinCode = 34,
  // CLogin_OnCheckPinCodeResult 0x9DB3B0, case 0 (PIN accepted).
  kWorldRequest = 35,
  // sub_9DB2D0; meaning unknown.
  kUnknownUILoginStart36 = 36,
  // sub_5C8360; meaning unknown.
  kUnknown37 = 37,
  // sub_5C8530; meaning unknown.
  kUnknown39 = 39,
  // CClientSocket_OnConnect 0x6106C0, migrate branch at 0x611107.
  kMigrateIn = 40,
  // CLogin_SendCheckDuplicatedIDPacket 0x9D4000, COutPacket at 0x9D409D.
  kCheckDuplicatedID = 41,
  // sub_E45FD0; meaning unknown.
  kUnknown44 = 44,
  // CLogin_SendDeleteCharPacket 0x9D3970, COutPacket at 0x9D3B7B.
  kDeleteCharacter = 45,
  // 0x9D42E0; KMST CP_ReservedDeleteCharacterConfirm.
  kReservedDeleteCharacterConfirm = 46,
  // 0x9D1B50; KMST CP_ReservedDeleteCharacterCancel.
  kReservedDeleteCharacterCancel = 47,
  // CClientSocket_OnConnect 0x6106C0; meaning unknown.
  kUnknownWvsApp49 = 49,
  // CSecurityClient method 0x1738190 (descriptive name), called by OnConnect.
  kSecurityClientLocale = 50,
  // Virtualized; live log value. KMST CWvsApp::Run sends 0x86 (v176 134).
  kPrivateServerPacket = 51,
  // CLogin_SendSelectCharPacket 0x9DA9B0; named after its sender.
  kLoginSendSelectCharPacket = 52,
  // CLogin_Init 0x9D8E90, empty, at its end; meaning unknown, needs no reply.
  kLoginInitRequest = 58,
  // CUIAlba::SendAlbaRequest 0xDBC940; KMST CP_AlbaRequest (same sender).
  kAlbaRequest = 60,
  // sub_E26810; meaning unknown.
  kUnknownUICharacterCard61 = 61,
  // CClientSocket_SendPermissionRequest 0x60E3C0, sent from OnConnect.
  kPermissionRequest = 66,
  // CLogin_SendCheckPasswordPacket 0x9DC1B0, COutPacket at 0x9DC58F.
  kCheckPassword = 67,
  // CLogin_SendSelectCharPacket 0x9DA9B0, COutPacket at 0x9DADFB.
  kSelectCharacter = 72,
  // CLogin_SendSelectCharWithSPWPacket 0x9E1BC0; named after its sender.
  kLoginSendSelectCharWithSPWPacket = 75,
  // CClientSocket_OnCheckAliveAck 0x612C70 @0x612C9C, reply to Server 34.
  kAliveAck = 76,
  // sub_16543B0; meaning unknown.
  kUnknown77 = 77,
  // CLogin_SendCheckPasswordPacket 0x9DC1B0 @0x9DC385, NMCO LoginAuth failed.
  kNmcoLoginAuthFailed = 79,
  // sub_9D0CA0; meaning unknown.
  kUnknown80 = 80,
  // CLogin_SendNewCharPacket 0x9D51A0, COutPacket at 0x9D5279.
  kCreateNewCharacter = 81,
  // sub_9D5390; meaning unknown.
  kUnknownLogin82 = 82,
  // sub_5DAAB0; KMST CP_UserTransferFieldRequest (same caller).
  kUserTransferFieldRequest = 85,
  // sub_78F580; v176 USER_TRANSFER_CHANNEL_REQUEST (order).
  kUserTransferChannelRequest = 86,
  // sub_78F780; v176 USER_TRANSFER_TO_HUB_REQUEST (order).
  kUserTransferToHubRequest = 87,
  // sub_7C6100; v176 WORLD_TRANSFER_REQUEST (order).
  kWorldTransferRequest = 88,
  // sub_7C6100; v176 WORLD_TRANSFER_SHINNING_STAR_REQUEST (order).
  kWorldTransferShinningStarRequest = 89,
  // sub_778480; KMST CP_UserMigrateToCashShopRequest (same caller).
  kUserMigrateToCashShopRequest = 90,
  // CUIPvPLauncher::OnStart 0x11626F0; v176 USER_MIGRATE_TO_PVP_REQUEST.
  kUserMigrateToPvpRequest = 91,
  // CUIPvPLauncher::OnStart 0x11626F0; v176 PARTY_MIGRATE_TO_PVP_REQUEST.
  kPartyMigrateToPvpRequest = 92,
  // MigrateToTargetFarm 0x14D7E00; KMST CP_UserMigrateToMonsterFarm.
  kUserMigrateToMonsterFarm = 93,
  // sub_1674FC0; KMST CP_UserMigrateToMonsterFarmByInviteItem (order).
  kUserMigrateToMonsterFarmByInviteItem = 94,
  // CUIAswanStart::OnButtonClicked 0xDCEEA0; KMST CP_UserTransferAswanRequest.
  kUserTransferAswanRequest = 95,
  // sub_16ACF90; KMST CP_UserTransferAswanReadyRequest (order).
  kUserTransferAswanReadyRequest = 96,
  // sub_12FFA00; KMST CP_AswanRetireRequest (order).
  kAswanRetireRequest = 97,
  // CUIPvPLauncherHardCore::OnCreate 0x1163A30; KMST CP_UserRequestPvPStatus.
  kUserRequestPvPStatus = 98,
  // sub_7CE050; KMST CP_UserMigrateToPveRequest (same caller).
  kUserMigrateToPveRequest = 99,
  // CUserLocal::HandleXKeyDown 0x14CF480; KMST CP_UserSitRequest (same sender).
  kUserSitRequest = 102,
  // sub_16A4FE0; KMST CP_UserPortableChairSitRequest (encodes).
  kUserPortableChairSitRequest = 103,
  // sub_167A6A0; meaning unknown.
  kUnknown104 = 104,
  // sub_1513D20; KMST CP_UserShootAttack (same caller).
  kUserShootAttack = 105,
  // sub_1549670; meaning unknown.
  kUnknownUserLocal106 = 106,
  // sub_1511F20; meaning unknown.
  kUnknownUserLocal107 = 107,
  // sub_15420C0; meaning unknown.
  kUnknown109 = 109,
  // sub_14C7A10; meaning unknown.
  kUnknownUserLocal110 = 110,
  // SetDamagedByHekatonFieldSkill 0x14D52D0; KMST CP_UserMagicAttack.
  kUserMagicAttack = 111,
  // sub_15396F0; KMST CP_UserBodyAttack (order).
  kUserBodyAttack = 112,
  // sub_7AAD10; KMST CP_UserAreaDotAttack (order).
  kUserAreaDotAttack = 113,
  // sub_1509750; KMST CP_UserMovingShootAttackPrepare (order).
  kUserMovingShootAttackPrepare = 114,
  // CUserLocal::Update 0x1526600; KMST CP_UserHit (same sender).
  kUserHit = 115,
  // CWvsContext::SendAndroidEmotionChange 0x16DAD00; named after its sender.
  kWvsContextSendAndroidEmotionChange = 116,
  // sub_16FFBA0; meaning unknown.
  kUnknown117 = 117,
  // SendActiveMonkeyEffectItemChange 0x17000F0; KMST CP_UserMonkeyEffectItem.
  kUserMonkeyEffectItem = 118,
  // SendActiveNickItemChange 0x16FFFC0; KMST CP_UserActivateNickItem.
  kUserActivateNickItem = 119,
  // sub_16DAE10; KMST CP_UserActivateDamageSkin (same caller).
  kUserActivateDamageSkin = 120,
  // SendDefaultWingItemChange 0x16FFD10; KMST CP_UserDefaultWingItem.
  kUserDefaultWingItem = 121,
  // SendKaiserTransformItemChange 0x16FFDF0; KMST CP_UserKaiserTransformWing.
  kUserKaiserTransformWing = 122,
  // SendKaiserTransformItemChange 0x16FFDF0; KMST CP_UserKaiserTransformTail.
  kUserKaiserTransformTail = 123,
  // sub_1499430; KMST CP_UserUpgradeTombEffect (encodes).
  kUserUpgradeTombEffect = 124,
  // sub_149A480; meaning unknown.
  kUnknown127 = 127,
  // sub_1110CA0; meaning unknown.
  kUnknown129 = 129,
  // sub_16D85F0; meaning unknown.
  kUnknownWvsContext130 = 130,
  // sub_16D1BC0; meaning unknown.
  kUnknownWvsContext131 = 131,
  // sub_1110BC0; meaning unknown.
  kUnknown132 = 132,
  // sub_ED3710; meaning unknown.
  kUnknown133 = 133,
  // CUserLocal::TalkToNpc 0x1504AF0; KMST CP_UserSelectNpc (same sender).
  kUserSelectNpc = 134,
  // sub_16DAEC0; KMST CP_UserRemoteShopOpenRequest (order).
  kUserRemoteShopOpenRequest = 135,
  // CScriptMan::OnAskAngelicBuster 0xC43C10; KMST CP_UserScriptMessageAnswer.
  kUserScriptMessageAnswer = 136,
  // CShopDlg::SendRechargeRequest 0xC57C40; KMST CP_UserShopRequest.
  kUserShopRequest = 137,
  // sub_F84F10; meaning unknown.
  kUnknown138 = 138,
  // CTrunkDlg::SendGetItemRequest 0xDA19C0; KMST CP_UserTrunkRequest.
  kUserTrunkRequest = 139,
  // sub_1700560; KMST CP_UserEntrustedShopRequest (order).
  kUserEntrustedShopRequest = 140,
  // sub_D3B060; KMST CP_UserStoreBankRequest (order).
  kUserStoreBankRequest = 141,
  // CTabReceive::ReceiveParcel 0xBA5520; KMST CP_UserParcelRequest.
  kUserParcelRequest = 142,
  // CUserLocal::DoActiveSkill_RepeatSkill 0x1547CB0; KMST CP_UserEffectLocal.
  kUserEffectLocal = 143,
  // sub_1536E40; KMST CP_UserSpecialEffectLocal (order).
  kUserSpecialEffectLocal = 144,
  // CUserLocal::TryDoingMagicAttack 0x14FAE10; KMST CP_UserFinalAttackRequest.
  kUserFinalAttackRequest = 145,
  // TryDoingMagicAttack 0x14FAE10; KMST CP_UserCreateAreaDotRequest.
  kUserCreateAreaDotRequest = 146,
  // sub_14DA2A0; KMST CP_UserCreateHolidomRequest (order).
  kUserCreateHolidomRequest = 147,
  // sub_1676500; KMST CP_ReqMakingSkillEff (order).
  kReqMakingSkillEff = 148,
  // CUIShopOptionScanner::OnCreate 0x11FCD80; KMST CP_ShopScannerRequest.
  kShopScannerRequest = 149,
  // CUIShopOptionScanResult_OnButtonClicked 0x11F8130; KMST CP_ShopLinkRequest.
  kShopLinkRequest = 150,
  // CAuction::RegisterItem 0x540C10; KMST CP_AuctionRequest (same sender).
  kAuctionRequest = 151,
  // CAdminShopDlg::SendTradeRequest 0x4B1F30; KMST CP_AdminShopRequest.
  kAdminShopRequest = 152,
  // sub_1678430; KMST CP_UserGatherItemRequest (order).
  kUserGatherItemRequest = 153,
  // sub_1678500; KMST CP_UserSortItemRequest (order).
  kUserSortItemRequest = 154,
  // sub_16A3360; KMST CP_UserChangeSlotPositionRequest (order).
  kUserChangeSlotPositionRequest = 155,
  // sub_1685320; KMST CP_UserTextEquipInfo (order).
  kUserTextEquipInfo = 156,
  // sub_16785D0; KMST CP_UserPopOrPushBagItemToInven (order).
  kUserPopOrPushBagItemToInven = 157,
  // sub_16786D0; KMST CP_UserBagToBagItem (order).
  kUserBagToBagItem = 158,
  // sub_16787B0; KMST CP_UserPourInBagToBag (order).
  kUserPourInBagToBag = 159,
  // sub_16ADC50; KMST CP_UserStatChangeItemUseRequest (order).
  kUserStatChangeItemUseRequest = 160,
  // sub_16A38E0; KMST CP_UserStatChangeItemCancelRequest (order).
  kUserStatChangeItemCancelRequest = 161,
  // sub_16845E0; KMST CP_UserStatChangeByPortableChairRequest (order).
  kUserStatChangeByPortableChairRequest = 162,
  // sub_16AE9E0; KMST CP_UserMobSummonItemUseRequest (order).
  kUserMobSummonItemUseRequest = 163,
  // SendPetFoodItemUseRequest 0x1679480; KMST CP_UserPetFoodItemUseRequest.
  kUserPetFoodItemUseRequest = 164,
  // sub_1679800; KMST CP_UserTamingMobFoodItemUseRequest (order).
  kUserTamingMobFoodItemUseRequest = 165,
  // SendScriptRunItemRequest 0x16AEBD0; KMST CP_UserScriptItemUseRequest.
  kUserScriptItemUseRequest = 166,
  // sub_16AE900; KMST CP_UserRecipeOpenItemUseRequest (encodes).
  kUserRecipeOpenItemUseRequest = 167,
  // sub_DC8620; meaning unknown.
  kUnknown168 = 168,
  // sub_DC3D70; meaning unknown.
  kUnknown169 = 169,
  // sub_DC22D0; meaning unknown.
  kUnknown170 = 170,
  // sub_DC2BF0; meaning unknown.
  kUnknown171 = 171,
  // SendItemUsePacket 0xDB32B0; KMST CP_UserConsumeCashItemUseRequest.
  kUserConsumeCashItemUseRequest = 172,
  // SendItemUsePacket 0xDB33B0; KMST CP_UserAdditionalSlotExtendItemUseRequest.
  kUserAdditionalSlotExtendItemUseRequest = 173,
  // 0x1675820; KMST CP_UserCashPetPickUpOnOffRequest.
  kUserCashPetPickUpOnOffRequest = 174,
  // sub_167AC00; KMST CP_UserCashPetSkillSettingRequest (order).
  kUserCashPetSkillSettingRequest = 175,
  // 0x113ED90; KMST CP_UserOptionChangeRequest.
  kUserOptionChangeRequest = 176,
  // sub_16DA8B0; KMST CP_UserDestroyPetItemRequest (order).
  kUserDestroyPetItemRequest = 177,
  // SendBridleItemUseRequest 0x16A3E10; KMST CP_UserBridleItemUseRequest.
  kUserBridleItemUseRequest = 178,
  // sub_16A46B0; KMST CP_UserSkillLearnItemUseRequest (order).
  kUserSkillLearnItemUseRequest = 179,
  // 0x1685640; KMST CP_UserSkillResetItemUseRequest.
  kUserSkillResetItemUseRequest = 180,
  // sub_16859B0; KMST CP_UserAbilityResetItemUseRequest (order).
  kUserAbilityResetItemUseRequest = 181,
  // sub_16A4850; KMST CP_UserAbilityChangeItemUseRequest (order).
  kUserAbilityChangeItemUseRequest = 182,
  // sub_1686110; KMST CP_UserExpConsumeItemUseRequest (order).
  kUserExpConsumeItemUseRequest = 183,
  // 0x1685D40; KMST CP_UserMonsterLifeInviteItemUseRequest.
  kUserMonsterLifeInviteItemUseRequest = 184,
  // sub_16AD1B0; meaning unknown.
  kUnknown185 = 185,
  // sub_16A04B0; meaning unknown.
  kUnknown186 = 186,
  // sub_1734B20; meaning unknown.
  kUnknown187 = 187,
  // sub_1735500; meaning unknown.
  kUnknown188 = 188,
  // sub_16771A0; meaning unknown.
  kUnknown189 = 189,
  // sub_166FD90; meaning unknown.
  kUnknown190 = 190,
  // sub_1677240; meaning unknown.
  kUnknown192 = 192,
  // sub_16864D0; KMST CP_UserExpItemGetRequest (encodes).
  kUserExpItemGetRequest = 193,
  // sub_1686AB0; KMST CP_UserCharSlotIncItemUseRequest (order).
  kUserCharSlotIncItemUseRequest = 194,
  // sub_1673D10; KMST CP_UserCharRenameItemUseRequest (order).
  kUserCharRenameItemUseRequest = 195,
  // sub_16799D0; KMST CP_UserKaiserColorChangeItemUseRequest (order).
  kUserKaiserColorChangeItemUseRequest = 196,
  // sub_16AEEF0; KMST CP_UserShopScannerItemUseRequest (order).
  kUserShopScannerItemUseRequest = 197,
  // sub_1679F10; KMST CP_UserMapTransferItemUseRequest (encodes).
  kUserMapTransferItemUseRequest = 198,
  // SendPortalScrollUseRequest 0x16DE630; KMST CP_UserPortalScrollUseRequest.
  kUserPortalScrollUseRequest = 199,
  // sub_16DE350; KMST CP_UserFieldTransferRequest (order).
  kUserFieldTransferRequest = 200,
  // sub_1679270; KMST CP_UserUpgradeItemUseRequest (order).
  kUserUpgradeItemUseRequest = 201,
  // sub_1679380; KMST CP_UserUpgradeAssistItemUseRequest (order).
  kUserUpgradeAssistItemUseRequest = 202,
  // sub_1678FA0; KMST CP_UserHyperUpgradeItemUseRequest (order).
  kUserHyperUpgradeItemUseRequest = 203,
  // sub_16790B0; KMST CP_UserExItemUpgradeItemUseRequest (order).
  kUserExItemUpgradeItemUseRequest = 204,
  // sub_16791B0; KMST CP_UserKarmaConsumeItemUseRequest (order).
  kUserKarmaConsumeItemUseRequest = 205,
  // sub_1678EA0; KMST CP_UserEventUpgradeItemUseRequest (order).
  kUserEventUpgradeItemUseRequest = 206,
  // sub_1678AF0; KMST CP_UserItemOptionUpgradeItemUseRequest (order).
  kUserItemOptionUpgradeItemUseRequest = 207,
  // sub_167AF70; KMST CP_UserAdditionalOptUpgradeItemUseRequest (order).
  kUserAdditionalOptUpgradeItemUseRequest = 208,
  // sub_716E30; KMST CP_UserItemSlotExtendItemUseRequest (order).
  kUserItemSlotExtendItemUseRequest = 209,
  // sub_1678BF0; KMST CP_UserWeaponTempItemOptionRequest (order).
  kUserWeaponTempItemOptionRequest = 210,
  // sub_1678CA0; KMST CP_UserItemSkillSocketUpgradeItemUseRequest (order).
  kUserItemSkillSocketUpgradeItemUseRequest = 211,
  // sub_1678DA0; KMST CP_UserItemSkillOptionUpgradeItemUseRequest (order).
  kUserItemSkillOptionUpgradeItemUseRequest = 212,
  // sub_716E30; KMST CP_UserFreeMiracleCubeItemUseRequest (order).
  kUserFreeMiracleCubeItemUseRequest = 213,
  // Update 0x71A300; KMST CP_UserEquipmentEnchantWithSingleUIRequest.
  kUserEquipmentEnchantWithSingleUIRequest = 214,
  // sub_1679900; KMST CP_UserUIOpenItemUseRequest (order).
  kUserUIOpenItemUseRequest = 215,
  // CWvsContext::SendBagItemRequest 0x16A3A80; KMST CP_UserBagItemUseRequest.
  kUserBagItemUseRequest = 216,
  // sub_1678890; KMST CP_UserItemReleaseRequest (order).
  kUserItemReleaseRequest = 217,
  // OnMemorialCubeResult 0x16A9E50; KMST CP_UserMemorialCubeOptionRequest.
  kUserMemorialCubeOptionRequest = 218,
  // sub_16EBDC0; KMST CP_UserUseNaviFlyingSkillRequest (same caller).
  kUserUseNaviFlyingSkillRequest = 219,
  // PutItem 0x126E490; KMST CP_UserChangeSoulCollectionRequest.
  kUserChangeSoulCollectionRequest = 220,
  // 0x126D340; KMST CP_UserSelectSoulSkillUpRequest.
  kUserSelectSoulSkillUpRequest = 221,
  // sub_16DA1F0; KMST CP_UserAbilityUpRequest (order).
  kUserAbilityUpRequest = 222,
  // sub_16DA3F0; KMST CP_UserAbilityMassUpRequest (order).
  kUserAbilityMassUpRequest = 223,
  // sub_16D9BC0; KMST CP_UserDotHeal (order).
  kUserDotHeal = 224,
  // sub_16D9AF0; KMST CP_UserChangeStatRequest (order).
  kUserChangeStatRequest = 225,
  // sub_16D9A30; KMST CP_UserChangeStatRequestByItemOption (order).
  kUserChangeStatRequestByItemOption = 226,
  // 0x16E9AD0; KMST CP_SetSonOfLinkedSkillRequest.
  kSetSonOfLinkedSkillRequest = 227,
  // sub_16DA630; KMST CP_UserSkillUpRequest (order).
  kUserSkillUpRequest = 228,
  // CUserLocal::TryDoingMagicAttack 0x14FAE10; KMST CP_UserSkillUseRequest.
  kUserSkillUseRequest = 229,
  // sub_1536B00; KMST CP_UserSkillCancelRequest (same caller).
  kUserSkillCancelRequest = 230,
  // sub_153C6E0; KMST CP_UserSkillPrepareRequest (encodes).
  kUserSkillPrepareRequest = 231,
  // sub_16F6D40; KMST CP_UserDropMoneyRequest (same caller).
  kUserDropMoneyRequest = 232,
  // sub_16F6F00; meaning unknown.
  kUnknownUIUserInfo233 = 233,
  // SendCharacterInfoRequest 0x17067B0; KMST CP_UserCharacterInfoRequest.
  kUserCharacterInfoRequest = 235,
  // sub_16DA8B0; meaning unknown.
  kUnknownCtrlPetSlot236 = 236,
  // sub_16D8520; meaning unknown.
  kUnknown237 = 237,
  // sub_1676E90; meaning unknown.
  kUnknown238 = 238,
  // sub_168F6C0; meaning unknown.
  kUnknown239 = 239,
  // sub_16AC610; meaning unknown.
  kUnknown240 = 240,
  // sub_168FBA0; meaning unknown.
  kUnknown241 = 241,
  // 0x16F70A0; KMST CP_UserRegisterPetAutoBuffRequest.
  kUserRegisterPetAutoBuffRequest = 242,
  // sub_16D3E70; KMST CP_UserTemporaryStatUpdateRequest (order).
  kUserTemporaryStatUpdateRequest = 243,
  // sub_14D9D40; KMST CP_UserPortalScriptRequest (encodes).
  kUserPortalScriptRequest = 244,
  // sub_14D0C40; KMST CP_UserPortalTeleportRequest (encodes).
  kUserPortalTeleportRequest = 245,
  // sub_1498480; KMST CP_UserCallingTeleportRequest (same caller).
  kUserCallingTeleportRequest = 246,
  // sub_16DB950; KMST CP_UserMapTransferRequest (same caller).
  kUserMapTransferRequest = 247,
  // CUIAntiMacro_OnButtonClicked 0xE76940; meaning unknown.
  kUnknownUIAntiMacro251 = 251,
  // sub_16EAFC0; KMST CP_UserClaimRequest (encodes).
  kUserClaimRequest = 252,
  // sub_BEC230; KMST CP_UserQuestRequest (encodes).
  kUserQuestRequest = 253,
  // sub_109A990; KMST CP_UserMedalReissueRequest (same caller).
  kUserMedalReissueRequest = 254,
  // OnTemporaryStatReset 0x16D3660; KMST CP_UserCalcDamageStatSetRequest.
  kUserCalcDamageStatSetRequest = 255,
  // CBox2DMan::DestroyBody 0x5A5240; KMST CP_UserB2BodyRequest (same sender).
  kUserB2BodyRequest = 256,
  // CUserLocal::ThrowGrenade 0x14CC4E0; KMST CP_UserThrowGrenade (same sender).
  kUserThrowGrenade = 257,
  // CGrenade::OnLimitTime 0x8D9B00; KMST CP_UserDestroyGrenade (same sender).
  kUserDestroyGrenade = 258,
  // sub_8DA3C0; KMST CP_UserCreateAuraByGrenade (order).
  kUserCreateAuraByGrenade = 259,
  // sub_8D99E0; KMST CP_UserSetMoveGrenade (order).
  kUserSetMoveGrenade = 260,
  // sub_A34C40; KMST CP_UserMacroSysDataModified (order).
  kUserMacroSysDataModified = 261,
  // sub_16A5A20; KMST CP_UserSelectNpcItemUseRequest (order).
  kUserSelectNpcItemUseRequest = 262,
  // sub_167A940; KMST CP_UserLotteryItemUseRequest (order).
  kUserLotteryItemUseRequest = 263,
  // sub_167AA40; KMST CP_UserRouletteStartRequest (order).
  kUserRouletteStartRequest = 264,
  // sub_166E590; KMST CP_UserRouletteResultRequest (order).
  kUserRouletteResultRequest = 265,
  // CUIItemMaker::RequestItemMake 0x101CEC0; KMST CP_UserItemMakeRequest.
  kUserItemMakeRequest = 266,
  // sub_7BECF0; meaning unknown.
  kUnknown267 = 267,
  // sub_16772C0; meaning unknown.
  kUnknown268 = 268,
  // sub_16D3240; meaning unknown.
  kUnknown269 = 269,
  // sub_C26A00; meaning unknown.
  kUnknownRepairDurabilityDlg270 = 270,
  // sub_C26A70; meaning unknown.
  kUnknownRepairDurabilityDlg271 = 271,
  // sub_149AFE0; KMST CP_UserClientTimerEndRequest (same caller).
  kUserClientTimerEndRequest = 273,
  // SendClientResolution 0x149E720; KMST CP_UserClientResolutionResult.
  kUserClientResolutionResult = 274,
  // sub_17001F0; KMST CP_UserFollowCharacterRequest (order).
  kUserFollowCharacterRequest = 275,
  // sub_16DAF50; KMST CP_UserFollowCharacterWithdraw (order).
  kUserFollowCharacterWithdraw = 276,
  // sub_1157CA0; KMST CP_UserSelectPQReward (order).
  kUserSelectPQReward = 277,
  // sub_11577D0; KMST CP_UserRequestPQReward (order).
  kUserRequestPQReward = 278,
  // CWvsContext::OnSetPassenserRequest 0x16E16F0; KMST CP_SetPassenserResult.
  kSetPassenserResult = 279,
  // sub_16D8670; meaning unknown.
  kUnknown281 = 281,
  // sub_14A1AB0; meaning unknown.
  kUnknownUserLocal282 = 282,
  // sub_16D1D20; meaning unknown.
  kUnknown283 = 283,
  // sub_171FF70; meaning unknown.
  kUnknown285 = 285,
  // RequestCreateItemPotLifeSlot 0x1721040; KMST CP_UserRequestCreateItemPot.
  kUserRequestCreateItemPot = 286,
  // sub_1720B00; KMST CP_UserRequestRemoveItemPot (order).
  kUserRequestRemoveItemPot = 287,
  // 0x17217D0; KMST CP_UserRequestIncItemPotLifeSatiety.
  kUserRequestIncItemPotLifeSatiety = 288,
  // 0x1720BC0; KMST CP_UserRequestCureItemPotLifeSick.
  kUserRequestCureItemPotLifeSick = 289,
  // 0x1720E80; KMST CP_UserRequestComplateToItemPot.
  kUserRequestComplateToItemPot = 290,
  // CUIPvPRevive::DrawGaugeBar 0x115B670; KMST CP_UserRequestRespawn.
  kUserRequestRespawn = 291,
  // 0x1692D40; KMST CP_UserConsumeHairItemUseRequest.
  kUserConsumeHairItemUseRequest = 292,
  // sub_8AF140; KMST CP_UserForceAtomCollision (order).
  kUserForceAtomCollision = 293,
  // sub_6D5360; KMST CP_UserDebuffObjCollision (order).
  kUserDebuffObjCollision = 294,
  // sub_149C680; KMST CP_UserUpdateLapidification (order).
  kUserUpdateLapidification = 295,
  // 0x16E1BF0; KMST CP_UserRequestCharacterPotentialSkillRandSet.
  kUserRequestCharacterPotentialSkillRandSet = 296,
  // 0x16E2020; KMST CP_UserRequestCharacterPotentialSkillRandSetUI.
  kUserRequestCharacterPotentialSkillRandSetUI = 297,
  // sub_16A2A30; KMST CP_UserProtectBuffOnDieItemRequest (same caller).
  kUserProtectBuffOnDieItemRequest = 300,
  // sub_149C980; KMST CP_UserKeyDownAreaMoving (same caller).
  kUserKeyDownAreaMoving = 301,
  // SendOpenWeddingExRoomRequest 0x16FEE70; KMST CP_UserCheckWeddingExRequest.
  kUserCheckWeddingExRequest = 302,
  // CFallingCatcher::Update 0x737D70; KMST CP_UserCatchDebuffCollision.
  kUserCatchDebuffCollision = 303,
  // OnAffectedAreaCreated 0x4C6990; KMST CP_UserAffectedAreaCreated.
  kUserAffectedAreaCreated = 304,
  // sub_4C02C0; KMST CP_UserAffectedAreaRemoved (same caller).
  kUserAffectedAreaRemoved = 305,
  // sub_AB92C0; meaning unknown.
  kUnknown306 = 306,
  // sub_1586010; meaning unknown.
  kUnknown309 = 309,
  // sub_16D7850; meaning unknown.
  kUnknown310 = 310,
  // CUserZeroSub::TryDoingTagAssist 0x1581500; meaning unknown.
  kUnknownUserZeroSub311 = 311,
  // sub_14AB3C0; meaning unknown.
  kUnknownField_FPSMode312 = 312,
  // sub_E94180; KMST CP_UserLuckyItemUseRequest (encodes).
  kUserLuckyItemUseRequest = 313,
  // sub_14C5050; meaning unknown.
  kUnknownField314 = 314,
  // CField::DoSlashCommandAdmin 0x7BFFC0; KMST CP_BroadcastMsg (same caller).
  kBroadcastMsg = 315,
  // CUIStatusBar::SendGroupMessage 0x12FAF70; KMST CP_GroupMessage (encodes).
  kGroupMessage = 316,
  // CUIStatusBar::SendGroupMessage 0x12FAF70; KMST CP_FieldUniverseMessage.
  kFieldUniverseMessage = 317,
  // sub_7AAEB0; KMST CP_Whisper (encodes).
  kWhisper = 318,
  // sub_12F9F10; meaning unknown.
  kUnknownUIStatusBar319 = 319,
  // CUIMessenger_OnDestroy 0x10AB8F0; KMST CP_Messenger (same caller).
  kMessenger = 320,
  // CBattleRpsGameDlg_OnButtonClicked 0x587AA0; KMST CP_MiniRoom (same sender).
  kMiniRoom = 321,
  // CPartyList::Init 0x12C7D90; KMST CP_PartyRequest (same sender).
  kPartyRequest = 322,
  // CWvsContext::OnPartyResult 0x1726170; KMST CP_PartyResult (order).
  kPartyResult = 323,
  // sub_1723C30; KMST CP_PartyInvitableSet (order).
  kPartyInvitableSet = 324,
  // SendExpInvitePacket 0x7287E0; KMST CP_ExpeditionRequest.
  kExpeditionRequest = 325,
  // CWvsContext::OnPartyResult 0x1726170; KMST CP_PartyAdverRequest (encodes).
  kPartyAdverRequest = 326,
  // CField::InputGuildName 0x79CE80; KMST CP_GuildRequest (same sender).
  kGuildRequest = 327,
  // CWvsContext::OnGuildResult 0x171B250; KMST CP_GuildResult (order).
  kGuildResult = 328,
  // CUIGuild::OnButtonClicked 0xFD1A00; KMST CP_GuildJoinRequest (order).
  kGuildJoinRequest = 329,
  // CUIGuild::OnButtonClicked 0xFD1A00; KMST CP_GuildJoinCancelRequest (order).
  kGuildJoinCancelRequest = 330,
  // sub_FB22A0; KMST CP_GuildJoinAccept (order).
  kGuildJoinAccept = 331,
  // sub_FB22A0; KMST CP_GuildJoinReject (order).
  kGuildJoinReject = 332,
  // CUIGuildContentRank::OnCreate 0xFDEF50; KMST CP_GuildContentRankRequest.
  kGuildContentRankRequest = 333,
  // CWvsContext_UI_Open 0x16AFBC0; KMST CP_TowerRankRequest (order).
  kTowerRankRequest = 334,
  // CField::DoSlashCommandAdmin 0x7BFFC0; KMST CP_Admin (same sender).
  kAdmin = 335,
  // sub_7D1EE0; KMST CP_Log (order).
  kLog = 336,
  // sub_78FD70; KMST CP_FriendRequest (order).
  kFriendRequest = 337,
  // CStage::OnSetField 0xCF6240; KMST CP_StarFriendRequest (same sender).
  kStarFriendRequest = 338,
  // sub_16BCEE0; meaning unknown.
  kUnknown340 = 340,
  // CMemoListDlg::SetRet 0xA64420; meaning unknown.
  kUnknownMemoListDlg341 = 341,
  // sub_7900E0; meaning unknown.
  kUnknown343 = 343,
  // sub_BA1D00; KMST CP_EnterOpenGateRequest (encodes).
  kEnterOpenGateRequest = 344,
  // sub_7BECF0; KMST CP_SlideRequest (order).
  kSlideRequest = 345,
  // sub_8BAAA0; KMST CP_FuncKeyMappedModified (same caller).
  kFuncKeyMappedModified = 346,
  // CRPSGameDlg::Update 0xC31650; KMST CP_RPSGame (same sender).
  kRPSGame = 347,
  // CGoStopRPSGameDlg_Update 0xC2DF90; KMST CP_GSRPSGame (order).
  kGSRPSGame = 348,
  // CStarPlanetGoStopRPSGameDlg_Update 0xC2E820; KMST CP_StarPlanet_GSRPSGame.
  kStarPlanetGSRPSGame = 349,
  // sub_7CA790; KMST CP_GSRPSForceSelect (order).
  kGSRPSForceSelect = 350,
  // CWvsContext::SendEngagementRequest 0x1693CB0; KMST CP_MarriageRequest.
  kMarriageRequest = 351,
  // SendGetItemRequest 0x1627000; KMST CP_WeddingWishListRequest.
  kWeddingWishListRequest = 352,
  // sub_1710AA0; meaning unknown.
  kUnknown354 = 354,
  // CUIMiniMap_OnMouseButton 0x10C9DE0; meaning unknown.
  kUnknownUIMiniMap355 = 355,
  // CGuildContentMemberMenu::OnButtonClicked 0xFCC030; KMST CP_AllianceRequest.
  kAllianceRequest = 356,
  // CWvsContext::OnAllianceResult 0x171E520; KMST CP_AllianceResult (encodes).
  kAllianceResult = 357,
  // sub_1716A70; meaning unknown.
  kUnknownWvsContext358 = 358,
  // sub_17171C0; meaning unknown.
  kUnknown360 = 360,
  // sub_17169A0; KMST CP_FamilyJoinResult (same caller).
  kFamilyJoinResult = 363,
  // CWvsContext::OnFamilySummonRequest 0x1717020; KMST CP_FamilySummonResult.
  kFamilySummonResult = 366,
  // sub_FD7060; meaning unknown.
  kUnknown368 = 368,
  // sub_16AD350; meaning unknown.
  kUnknown369 = 369,
  // sub_16AD590; meaning unknown.
  kUnknown370 = 370,
  // sub_735D30; meaning unknown.
  kUnknown371 = 371,
  // CWvsContext_OnBlessingOfGreatnessResult 0x16E65B0; meaning unknown.
  kUnknownWvsContext372 = 372,
  // sub_735D30; meaning unknown.
  kUnknownWvsContext373 = 373,
  // sub_173D300; meaning unknown.
  kUnknown375 = 375,
  // sub_15A5520; meaning unknown.
  kUnknown376 = 376,
  // sub_6694F0; meaning unknown.
  kUnknown377 = 377,
  // sub_15BC830; meaning unknown.
  kUnknown378 = 378,
  // sub_5C37D0; meaning unknown.
  kUnknown379 = 379,
  // sub_1509CE0; meaning unknown.
  kUnknown380 = 380,
  // sub_149AC30; meaning unknown.
  kUnknown381 = 381,
  // sub_149ADB0; meaning unknown.
  kUnknownUserLocal382 = 382,
  // sub_1491ED0; meaning unknown.
  kUnknown383 = 383,
  // sub_1491F50; KMST CP_RequestSetBlessOfDarkness (same caller).
  kRequestSetBlessOfDarkness = 384,
  // CStage::OnSetField 0xCF6240; KMST CP_RequestSetHpBaseDamage (same caller).
  kRequestSetHpBaseDamage = 385,
  // CMobPool::OnMobCrcKeyChanged 0xAF2A80; KMST CP_MobCrcKeyChangedReply.
  kMobCrcKeyChangedReply = 386,
  // sub_1071BE0; KMST CP_MakingSkillRequest (encodes).
  kMakingSkillRequest = 387,
  // sub_14B21E0; KMST CP_BroadcastEffectToSplit (encodes).
  kBroadcastEffectToSplit = 388,
  // sub_149BEB0; KMST CP_BroadcastOneTimeActionToSplit (same caller).
  kBroadcastOneTimeActionToSplit = 389,
  // sub_149BF40; meaning unknown.
  kUnknown390 = 390,
  // sub_1532BF0; KMST CP_MicroBuffEndTime (same caller).
  kMicroBuffEndTime = 392,
  // sub_16870B0; KMST CP_RequestSessionValue (order).
  kRequestSessionValue = 393,
  // sub_78F940; KMST CP_UserTransferFreeMarketRequest (encodes).
  kUserTransferFreeMarketRequest = 394,
  // OnRequestSetStealSkillSlot 0x1538BA0; KMST CP_UserRequestSetStealSkillSlot.
  kUserRequestSetStealSkillSlot = 395,
  // sub_1532F10; KMST CP_UserRequestStealSkillMemory (order).
  kUserRequestStealSkillMemory = 396,
  // OnRequestTargetStealSkillList 0x15330B0; KMST CP_UserRequestStealSkillList.
  kUserRequestStealSkillList = 397,
  // sub_16D6490; meaning unknown.
  kUnknown399 = 399,
  // sub_E4C430; KMST CP_ResetCrossHunterAlert (same caller).
  kResetCrossHunterAlert = 401,
  // SendChapterCompleteRequest 0xE4DB10; KMST CP_CrossHunterCompleteRequest.
  kCrossHunterCompleteRequest = 402,
  // CUICrossHunter::SendShopRequest 0xE4CA00; KMST CP_CrossHunterShopRequest.
  kCrossHunterShopRequest = 403,
  // sub_169BEA0; KMST CP_UserEquipSlotLevelMinusItemUseRequest (order).
  kUserEquipSlotLevelMinusItemUseRequest = 404,
  // CBoardGameCell::OpenCard 0xE17850; KMST CP_BoardGameRequest (same sender).
  kBoardGameRequest = 405,
  // 0x1533230; KMST CP_UserRequestFlyingSwordStart.
  kUserRequestFlyingSwordStart = 406,
  // sub_E0B210; KMST CP_BingoRequest (order).
  kBingoRequest = 407,
  // sub_E0BB90; KMST CP_BingoCassandraRequest (order).
  kBingoCassandraRequest = 408,
  // CMob::TryResetUserControlKeydownAttack 0xAE99B0; KMST CP_ActionBarRequest.
  kActionBarRequest = 409,
  // sub_1493600; KMST CP_UserRequestSetOffTrinity (order).
  kUserRequestSetOffTrinity = 410,
  // sub_10A8DE0; KMST CP_MesoRangerRequest (same caller).
  kMesoRangerRequest = 411,
  // sub_1493680; KMST CP_UserRequestSetSmashCount (same caller).
  kUserRequestSetSmashCount = 412,
  // sub_16DA6F0; KMST CP_UserHyperSkillUpRequest (order).
  kUserHyperSkillUpRequest = 413,
  // sub_16DA7A0; KMST CP_UserHyperSkillResetRequset (encodes).
  kUserHyperSkillResetRequset = 414,
  // CWvsContext::SetDressChangedState 0x1675CA0; meaning unknown.
  kUnknownWvsContext415 = 415,
  // sub_E9DDC0; meaning unknown.
  kUnknownUIEntry416 = 416,
  // sub_7CE050; meaning unknown.
  kUnknown417 = 417,
  // OnReturnEffectConfirm 0x1694990; KMST CP_UserReturnEffectResponse.
  kUserReturnEffectResponse = 418,
  // sub_7CE050; KMST CP_GetServerTime (order).
  kGetServerTime = 419,
  // sub_7CA790; KMST CP_GetCharacterPosition (order).
  kGetCharacterPosition = 420,
  // sub_149CA90; KMST CP_UserRequestChangeMobZoneState (order).
  kUserRequestChangeMobZoneState = 421,
  // SendCoreSlotChangeRequest 0x6D87E0; KMST CP_EvolvingRequest.
  kEvolvingRequest = 422,
  // CUIItemMixer::SendMixerRequest 0x1020EF0; KMST CP_UserMixerRequest (order).
  kUserMixerRequest = 423,
  // sub_13255C0; KMST CP_SummonEventReward (order).
  kSummonEventReward = 424,
  // CUIMysticField_OnButtonClicked 0x13265D0; KMST CP_MysticFieldMove (order).
  kMysticFieldMove = 425,
  // CUIYutGame::CheckFinish 0x1408700; KMST CP_YutGameRequest (same sender).
  kYutGameRequest = 426,
  // sub_10212B0; KMST CP_UserJewelCraftRequest (encodes).
  kUserJewelCraftRequest = 427,
  // sub_1021420; meaning unknown.
  kUnknown428 = 428,
  // sub_1675D70; KMST CP_ValuePackRequest (same caller).
  kValuePackRequest = 429,
  // sub_1462470; KMST CP_WaitQueueRequest (encodes).
  kWaitQueueRequest = 430,
  // sub_F2CB10; meaning unknown.
  kUnknown432 = 432,
  // sub_1673E40; meaning unknown.
  kUnknown433 = 433,
  // CTabCollectPiece::GetReward 0xF89D80; KMST CP_GetRewardRequest.
  kGetRewardRequest = 434,
  // 0x1084370; KMST CP_MapleStyleBonusRequest.
  kMapleStyleBonusRequest = 435,
  // CUIMapleStyle::OnButtonClicked 0x1085E80; KMST CP_MapleStyleAdviceRequest.
  kMapleStyleAdviceRequest = 436,
  // CUserLocal::ShowAlamQuestList 0x14B6C70; KMST CP_MapleStyleSetScoreRequest.
  kMapleStyleSetScoreRequest = 437,
  // CTabMentoringMain::OnButtonClicked 0x10A40C0; KMST CP_Mentoring.
  kMentoring = 438,
  // CWvsContext_UI_Open 0x16AFBC0; KMST CP_GetLotteryResult (order).
  kGetLotteryResult = 439,
  // CUserLocal::ShowAlamQuestList 0x14B6C70; KMST CP_RootabyssEnterRequest.
  kRootabyssEnterRequest = 440,
  // sub_7CF330; KMST CP_UserSetItemAction (order).
  kUserSetItemAction = 441,
  // CUIBitsInventory::CanPutItemIntoSlot 0x13FC990; KMST CP_UserSetBitsCase.
  kUserSetBitsCase = 442,
  // CUIAntiMacroLoginSvr_OnKey 0xE5A5D0; meaning unknown.
  kUnknownUIAntiMacroLoginSvr444 = 444,
  // sub_11AC690; meaning unknown.
  kUnknown445 = 445,
  // sub_1332A40; KMST CP_TimeGateRequest (same caller).
  kTimeGateRequest = 446,
  // sub_4CDAC0; KMST CP_UserSelectAndroid (order).
  kUserSelectAndroid = 448,
  // CUserLocal::CheckNpcSpeechQuest 0x14ADF40; KMST CP_UserCompleteNpcSpeech.
  kUserCompleteNpcSpeech = 449,
  // sub_149DCC0; KMST CP_UserCompleteAnotherUserCheck (same caller).
  kUserCompleteAnotherUserCheck = 450,
  // sub_16D7A50; meaning unknown.
  kUnknown451 = 451,
  // sub_16D7BA0; meaning unknown.
  kUnknown452 = 452,
  // OnUserDamageOnFallingCheck 0x16D7CF0; KMST CP_UserDamageOnFallingCheck.
  kUserDamageOnFallingCheck = 453,
  // OnPersonalShopBuyCheck 0x16D7E20; KMST CP_UserCompletePersonalShopBuyCheck.
  kUserCompletePersonalShopBuyCheck = 454,
  // sub_16763F0; meaning unknown.
  kUnknown455 = 455,
  // sub_166F470; meaning unknown.
  kUnknown456 = 456,
  // CAddAttackAfterSkill::ResetAddSkill 0x4A6CF0; KMST CP_AddAttackReset.
  kAddAttackReset = 458,
  // sub_EE8120; KMST CP_SetEventNameTag (encodes).
  kSetEventNameTag = 459,
  // sub_4C5E60; KMST CP_UserAffectedAreaRemoveByTime (order).
  kUserAffectedAreaRemoveByTime = 460,
  // CUIJobFreeChange_OnButtonClicked 0x1032E20; KMST CP_RequestFreeChangeJob.
  kRequestFreeChangeJob = 461,
  // sub_E80CF0; KMST CP_LibraryStartScript (same caller).
  kLibraryStartScript = 462,
  // sub_166F930; KMST CP_ChannelUserCountRequest (same caller).
  kChannelUserCountRequest = 463,
  // sub_10408D0; meaning unknown.
  kUnknown464 = 464,
  // sub_EC6350; meaning unknown.
  kUnknown465 = 465,
  // sub_16BC340; meaning unknown.
  kUnknown466 = 466,
  // sub_16BC5E0; meaning unknown.
  kUnknown467 = 467,
  // sub_16BC9A0; meaning unknown.
  kUnknown468 = 468,
  // sub_1676920; meaning unknown.
  kUnknown469 = 469,
  // sub_1673250; meaning unknown.
  kUnknown470 = 470,
  // sub_149F620; meaning unknown.
  kUnknownUserLocal471 = 471,
  // sub_166FA10; meaning unknown.
  kUnknown472 = 472,
  // sub_1676D40; meaning unknown.
  kUnknown473 = 473,
  // CUserLocal::DoActiveSkill_RepeatSkill 0x1547CB0; meaning unknown.
  kUnknownUserLocal474 = 474,
  // CUISoulWaitingLines_OnButtonClicked 0x127E530; KMST CP_SoulDungeonSys.
  kSoulDungeonSys = 475,
  // SendRequest 0xE41520; KMST CP_UserCoordinationContestRequest.
  kUserCoordinationContestRequest = 476,
  // sub_167BA30; KMST CP_UserSoulEffectRequest (same caller).
  kUserSoulEffectRequest = 477,
  // sub_16DCC80; KMST CP_UserSpinOffNewModifyRequest (same caller).
  kUserSpinOffNewModifyRequest = 478,
  // sub_128DDE0; meaning unknown.
  kUnknownUISpinOffChapter479 = 479,
  // sub_168F430; meaning unknown.
  kUnknownTabBlackList480 = 480,
  // sub_166F8C0; meaning unknown.
  kUnknown481 = 481,
  // sub_E102F0; meaning unknown.
  kUnknownUIBlockbuster482 = 482,
  // sub_130D500; meaning unknown.
  kUnknown483 = 483,
  // sub_1609B40; meaning unknown.
  kUnknown485 = 485,
  // sub_BC73A0; KMST CP_PetAction (encodes).
  kPetAction = 486,
  // CPet::ParseCommand 0xBC4050; KMST CP_PetInteractionRequest (same sender).
  kPetInteractionRequest = 487,
  // CPet::SendDropPickUpRequest 0xBC2330; KMST CP_PetDropPickUpRequest.
  kPetDropPickUpRequest = 488,
  // sub_16AE740; KMST CP_PetStatChangeItemUseRequest (order).
  kPetStatChangeItemUseRequest = 489,
  // 0xBC24F0; KMST CP_PetUpdateExceptionListRequest.
  kPetUpdateExceptionListRequest = 490,
  // SendPetFoodItemUseRequestByPet 0x1679650; KMST CP_PetFoodItemUseRequest.
  kPetFoodItemUseRequest = 491,
  // sub_BC2600; KMST CP_PetOpenShop (same caller).
  kPetOpenShop = 492,
  // sub_160BB10; meaning unknown.
  kUnknown495 = 495,
  // CSkillPet::DoAction 0x60AEA0; KMST CP_SkillPetAction (same sender).
  kSkillPetAction = 496,
  // sub_60BEC0; meaning unknown.
  kUnknown497 = 497,
  // sub_160DCE0; meaning unknown.
  kUnknown502 = 502,
  // sub_D5E630; meaning unknown.
  kUnknown503 = 503,
  // sub_D50560; KMST CP_SummonedHit (encodes).
  kSummonedHit = 504,
  // sub_D482B0; KMST CP_SummonedSkill (encodes).
  kSummonedSkill = 505,
  // sub_D48B60; KMST CP_Remove (same caller).
  kRemove = 506,
  // CSummoned::TryDoingAttackForPvP 0xD48000; KMST CP_SummonedAttackPvP.
  kSummonedAttackPvP = 507,
  // sub_D48580; meaning unknown.
  kUnknown508 = 508,
  // sub_D5FAF0; meaning unknown.
  kUnknown509 = 509,
  // sub_15FC680; meaning unknown.
  kUnknown512 = 512,
  // sub_149C700; meaning unknown.
  kUnknownUserLocal513 = 513,
  // sub_15FB3F0; meaning unknown.
  kUnknown516 = 516,
  // sub_4D4E20; KMST CP_AndroidActionSet (same caller).
  kAndroidActionSet = 517,
  // sub_15FE940; meaning unknown.
  kUnknown520 = 520,
  // sub_8B5DC0; KMST CP_FoxManActionSetUseRequest (same caller).
  kFoxManActionSetUseRequest = 521,
  // sub_15FE340; meaning unknown.
  kUnknown524 = 524,
  // sub_73BCE0; meaning unknown.
  kUnknown525 = 525,
  // sub_73C130; meaning unknown.
  kUnknown526 = 526,
  // sub_73A9F0; meaning unknown.
  kUnknown527 = 527,
  // SaveQuickslotKeyMap 0xC13F20; KMST CP_QuickslotKeyMappedModified.
  kQuickslotKeyMappedModified = 529,
  // sub_152C360; KMST CP_PassiveskillInfoUpdate (same caller).
  kPassiveskillInfoUpdate = 530,
  // sub_1656EC0; meaning unknown.
  kUnknown531 = 531,
  // sub_8F9340; meaning unknown.
  kUnknown532 = 532,
  // sub_1498330; meaning unknown.
  kUnknownUserLocal533 = 533,
  // sub_14B75F0; meaning unknown.
  kUnknownUserLocal534 = 534,
  // CUIEgoEquip_Update 0xE98D60; meaning unknown.
  kUnknownUIEgoEquip536 = 536,
  // sub_E97530; meaning unknown.
  kUnknown537 = 537,
  // sub_E94250; KMST CP_EgoEquipCreateUpgradeItemCostRequest (same caller).
  kEgoEquipCreateUpgradeItemCostRequest = 538,
  // CUIEgoEquip_OnButtonClicked 0xE988C0; KMST CP_EgoEquipTalkRequest (order).
  kEgoEquipTalkRequest = 539,
  // DropItemOnUpgradeBox 0xE9AAE0; KMST CP_EgoEquipCheckUpdateItemRequest.
  kEgoEquipCheckUpdateItemRequest = 540,
  // sub_FFA580; KMST CP_InheritanceInfoRequest (order).
  kInheritanceInfoRequest = 541,
  // sub_FFA5F0; KMST CP_InheritanceUpgradeRequest (order).
  kInheritanceUpgradeRequest = 542,
  // sub_13230E0; KMST CP_MirrorReadingSelectBookRequest (order).
  kMirrorReadingSelectBookRequest = 543,
  // CUIMessenger::OnCreate 0x10C0840; KMST CP_LikePoint (order).
  kLikePoint = 544,
  // OnButtonClicked 0xE59D80; KMST CP_User10thStreamingURLRequest.
  kUser10thStreamingURLRequest = 545,
  // sub_16A0F20; KMST CP_UserUpdateMapleTVShowTime (same caller).
  kUserUpdateMapleTVShowTime = 546,
  // CUIStudyMakingSkill::Update 0x13242E0; KMST CP_MirrorStudyComplete.
  kMirrorStudyComplete = 548,
  // sub_149CE60; KMST CP_RequestArrowPlaterObj (encodes).
  kRequestArrowPlaterObj = 549,
  // sub_16D7F60; meaning unknown.
  kUnknown550 = 550,
  // sub_1281EE0; meaning unknown.
  kUnknownUIEventLotteryDlg551 = 551,
  // sub_1282090; meaning unknown.
  kUnknownUIEventLotteryDlg552 = 552,
  // sub_100ADC0; meaning unknown.
  kUnknown554 = 554,
  // 0x87B870; KMST CP_UserFieldAttackObjRequestBoarding.
  kUserFieldAttackObjRequestBoarding = 555,
  // 0x87B5C0; KMST CP_UserFieldAttackObjRequestGetOff.
  kUserFieldAttackObjRequestGetOff = 556,
  // CWvsContext::OnMonsterBattleSystemResult 0x1714250; KMST CP_MonsterBattle.
  kMonsterBattle = 557,
  // CUIBossArenaMatch::OnButtonClicked 0xE1C6F0; KMST CP_BossArenaMatchRequest.
  kBossArenaMatchRequest = 558,
  // sub_AB8240; KMST CP_MobUserControlSkillQPush (same caller).
  kMobUserControlSkillQPush = 560,
  // CMob::TryDoingUserControlSkill 0xAE91C0; KMST CP_MobUserControlSkillQPop.
  kMobUserControlSkillQPop = 561,
  // sub_AB4E30; meaning unknown.
  kUnknownField562 = 562,
  // sub_53D6B0; meaning unknown.
  kUnknownWvsContext564 = 564,
  // sub_DD9490; KMST CP_AttendanceEventRewardReq (same caller).
  kAttendanceEventRewardReq = 565,
  // OnButtonClicked 0xDDC5D0; KMST CP_UIAttendanceGhostChangeReq.
  kUIAttendanceGhostChangeReq = 566,
  // sub_724D70; KMST CP_EventUIReq (order).
  kEventUIReq = 567,
  // OnButtonClicked 0xDDB920; KMST CP_AttendanceEventSelectReward.
  kAttendanceEventSelectReward = 568,
  // sub_16E3980; KMST CP_UserSetCustomizeEffect (order).
  kUserSetCustomizeEffect = 569,
  // sub_14B4770; KMST CP_UserCustomizeEffectItemModify (order).
  kUserCustomizeEffectItemModify = 570,
  // TryFieldTransfer 0xF98A50; KMST CP_UserGrowthHelperRequest.
  kUserGrowthHelperRequest = 571,
  // sub_13EB030; meaning unknown.
  kUnknown572 = 572,
  // CUIMannequin::SendMannequinRequest 0x107A960; named after its sender.
  kUIMannequinSendMannequinRequest = 573,
  // CUIButterFlyCustomize::OnButtonClicked 0xE521B0; KMST CP_UserBufferFlyReq.
  kUserBufferFlyReq = 574,
  // sub_15178D0; KMST CP_UserNonTargetForceAtomAttack (order).
  kUserNonTargetForceAtomAttack = 575,
  // _OnButtonClicked_Exp 0x13D2CA0; KMST CP_UserRunScript.
  kUserRunScript = 576,
  // sub_132C500; KMST CP_CheckBossPartyByScript (order).
  kCheckBossPartyByScript = 577,
  // sub_1493EC0; KMST CP_SetGoToShineCityWaitField (order).
  kSetGoToShineCityWaitField = 578,
  // 0x129DB50; KMST CP_SetStarplanetMiniGameCustomizingOption.
  kSetStarplanetMiniGameCustomizingOption = 579,
  // sub_12B72B0; KMST CP_StarPlanetTrendShopSetAvatar (order).
  kStarPlanetTrendShopSetAvatar = 580,
  // sub_12B8660; KMST CP_StarPlanetTrendShopRestoreAvatar (order).
  kStarPlanetTrendShopRestoreAvatar = 581,
  // CWvsContext::GetStarPlanetRankerList 0x169F5B0; KMST CP_StarPlanetRequest.
  kStarPlanetRequest = 582,
  // sub_12A0B00; meaning unknown.
  kUnknown583 = 583,
  // sub_12A0A60; meaning unknown.
  kUnknown584 = 584,
  // sub_1298700; KMST CP_StarPlanetMatching_RegisterReq (same caller).
  kStarPlanetMatchingRegisterReq = 601,
  // OnDestroy 0x1298440; KMST CP_StarPlanetMatching_UnRegisterReq.
  kStarPlanetMatchingUnRegisterReq = 602,
  // sub_129A840; meaning unknown.
  kUnknownUIStarPlanetMatching604 = 604,
  // sub_12987C0; meaning unknown.
  kUnknownUIStarPlanetMatching605 = 605,
  // sub_1298600; meaning unknown.
  kUnknownUIStarPlanetMatching606 = 606,
  // sub_12A0100; meaning unknown.
  kUnknown610 = 610,
  // CUIStarPlanetInvitation::CheckInvitation 0xCFDE60; meaning unknown.
  kUnknownUIStarPlanetInvitation613 = 613,
  // sub_CFE0C0; meaning unknown.
  kUnknown614 = 614,
  // sub_153A1A0; KMST CP_UserFlameOrbRequest (encodes).
  kUserFlameOrbRequest = 617,
  // Update 0x1080E00; KMST CP_User_SADResultUI_Close.
  kUserSADResultUIClose = 618,
  // SendChangePacket 0x105B120; KMST CP_FreeLookChangeRequest.
  kFreeLookChangeRequest = 619,
  // OnFreeLookChangeUIOpen 0x1493C70; KMST CP_FreeLookChangeUIOpenFailed.
  kFreeLookChangeUIOpenFailed = 620,
  // sub_1261430; KMST CP_UserSmartPhoneCallRequest (order).
  kUserSmartPhoneCallRequest = 621,
  // sub_102E020; KMST CP_UserJaguarChangeRequest (order).
  kUserJaguarChangeRequest = 622,
  // sub_149E430; KMST CP_FPSLog (encodes).
  kFPSLog = 623,
  // sub_1544490; meaning unknown.
  kUnknownUserLocal625 = 625,
  // sub_57EDA0; meaning unknown.
  kUnknownPatrolMobMan626 = 626,
  // sub_1711870; meaning unknown.
  kUnknownWorldMapDlg627 = 627,
  // CUserLocal::TryDoingShootAttack 0x14F1E30; meaning unknown.
  kUnknownUserLocal628 = 628,
  // sub_1676DC0; meaning unknown.
  kUnknown629 = 629,
  // sub_1194B30; meaning unknown.
  kUnknown630 = 630,
  // sub_1494BB0; meaning unknown.
  kUnknown631 = 631,
  // sub_16769E0; meaning unknown.
  kUnknown632 = 632,
  // sub_14945C0; meaning unknown.
  kUnknown634 = 634,
  //  ; meaning unknown.
  kUnknown635 = 635,
  // sub_E06310; meaning unknown.
  kUnknown636 = 636,
  // sub_AE6B20; meaning unknown.
  kUnknownMob641 = 641,
  // sub_AB69E0; meaning unknown.
  kUnknown642 = 642,
  // sub_AB8FE0; meaning unknown.
  kUnknown643 = 643,
  // sub_A958C0; meaning unknown.
  kUnknown644 = 644,
  // sub_A958C0; meaning unknown.
  kUnknown645 = 645,
  // sub_AB6B70; meaning unknown.
  kUnknown646 = 646,
  // sub_AB6EA0; meaning unknown.
  kUnknown647 = 647,
  // sub_A94860; KMST CP_MobAttackMob (encodes).
  kMobAttackMob = 648,
  // MobDelaySkill::UpdateSequenceMode 0xACC4F0; KMST CP_MobSkillDelayEnd.
  kMobSkillDelayEnd = 649,
  // sub_AB7380; KMST CP_MobTimeBombEnd (order).
  kMobTimeBombEnd = 650,
  // sub_AB74F0; KMST CP_MobEscortCollision (order).
  kMobEscortCollision = 651,
  // sub_AB7590; KMST CP_MobRequestEscortInfo (order).
  kMobRequestEscortInfo = 652,
  // sub_AB7630; KMST CP_MobEscortStopEndRequest (order).
  kMobEscortStopEndRequest = 653,
  // sub_AE04D0; KMST CP_MobAreaAttackDisease (order).
  kMobAreaAttackDisease = 654,
  // sub_A9CA40; KMST CP_MobExplosionStart (order).
  kMobExplosionStart = 655,
  // sub_AB6790; KMST CP_MobLiftingEnd (order).
  kMobLiftingEnd = 656,
  // sub_AB77B0; KMST CP_MobUpdateFixedMoveDir (order).
  kMobUpdateFixedMoveDir = 657,
  // sub_AB7A30; KMST CP_MobCreateFireWalk (order).
  kMobCreateFireWalk = 658,
  // sub_AB7CB0; KMST CP_MobAfterDeadRequest (order).
  kMobAfterDeadRequest = 659,
  // CMob::DamageShareInfoUpdate 0xAB7E20; KMST CP_MobDamageShareInfo.
  kMobDamageShareInfo = 660,
  // sub_AB7D40; KMST CP_MobCreateAffectedArea (encodes).
  kMobCreateAffectedArea = 661,
  // sub_B584C0; meaning unknown.
  kUnknown664 = 664,
  // sub_B60120; meaning unknown.
  kUnknown665 = 665,
  // CReactorPool::HitGatherReactor 0xC1E710; KMST CP_ReactorHit (encodes).
  kReactorHit = 672,
  // CReactorPool::CheckClick 0xC20C50; KMST CP_ReactorClick (order).
  kReactorClick = 673,
  // sub_C1DDA0; KMST CP_ReactorRectInMob (order).
  kReactorRectInMob = 674,
  // CReactorPool::CheckOnkey 0xC1DAD0; KMST CP_ReactorOnKey (same sender).
  kReactorOnKey = 675,
  // sub_78DA40; meaning unknown.
  kUnknown677 = 677,
  // sub_167A310; meaning unknown.
  kUnknown680 = 680,
  // CField::DoSlashCommandAdmin 0x7BFFC0; KMST CP_EventStart (same caller).
  kEventStart = 683,
  // sub_856290; KMST CP_SnowBallHit (encodes).
  kSnowBallHit = 684,
  // sub_855D60; meaning unknown.
  kUnknown685 = 685,
  // sub_7DC870; meaning unknown.
  kUnknown686 = 686,
  // sub_7CF330; meaning unknown.
  kUnknown687 = 687,
  // sub_7F5CB0; meaning unknown.
  kUnknown688 = 688,
  // sub_112F500; meaning unknown.
  kUnknownUIMonsterCarnival691 = 691,
  // CUIFieldItem_OnMouseButton 0xF7F350; meaning unknown.
  kUnknownUIFieldItemInventory694 = 694,
  // sub_7DDAB0; meaning unknown.
  kUnknown696 = 696,
  // sub_1723B80; KMST CP_INVITE_PARTY_MATCH (encodes).
  kInvitePartyMatch = 698,
  // sub_1723630; meaning unknown.
  kUnknown699 = 699,
  // sub_17236A0; meaning unknown.
  kUnknown700 = 700,
  // sub_1723710; meaning unknown.
  kUnknownTabPartySearch701 = 701,
  // sub_1723780; meaning unknown.
  kUnknown702 = 702,
  // sub_17237F0; meaning unknown.
  kUnknown703 = 703,
  // CStage::OnSetField 0xCF6240; meaning unknown.
  kUnknownStage705 = 705,
  // sub_790480; meaning unknown.
  kUnknownField706 = 706,
  // sub_149BDE0; meaning unknown.
  kUnknownUserLocal707 = 707,
  // sub_149BDE0; meaning unknown.
  kUnknownUserLocal708 = 708,
  // sub_11AC690; meaning unknown.
  kUnknown710 = 710,
  // CRuneStoneMgrForClient::FindRuneStone 0xC3B140; KMST CP_RuneStoneUseReq.
  kRuneStoneUseReq = 711,
  // CRuneStoneMgrForClient::KeyInput 0xC3A700; KMST CP_RuneStoneSkillReq.
  kRuneStoneSkillReq = 712,
  // sub_7F8680; KMST CP_ObtacleAtomCollision (order).
  kObtacleAtomCollision = 713,
  // sub_613BD0; KMST CP_TimerGaugeTimeout (order).
  kTimerGaugeTimeout = 714,
  // SendHackCheckPacket 0x737260; KMST CP_FallingCatcherHackCheck.
  kFallingCatcherHackCheck = 715,
  // CUICookMiniGame::SetRewardPhase 0xE3A760; KMST CP_CookGameRequest.
  kCookGameRequest = 716,
  // CField_FPSMode::OnKey 0x7F1740; KMST CP_FPSModeExitRequest (same sender).
  kFPSModeExitRequest = 717,
  // sub_10E8CB0; meaning unknown.
  kUnknown718 = 718,
  // sub_12FFA00; meaning unknown.
  kUnknown719 = 719,
  // CUIRhythmGame::SetResult 0x11BED20; KMST CP_RhythmGame_HitNote.
  kRhythmGameHitNote = 721,
  // sub_842A20; KMST CP_RhythmGame_StartRegion (order).
  kRhythmGameStartRegion = 722,
  // sub_849E60; KMST CP_RhythmGame_EndRegion (encodes).
  kRhythmGameEndRegion = 723,
  // sub_849E60; meaning unknown.
  kUnknown724 = 724,
  // sub_11BFF80; meaning unknown.
  kUnknown725 = 725,
  // sub_842460; meaning unknown.
  kUnknown726 = 726,
  // sub_8424E0; meaning unknown.
  kUnknown727 = 727,
  // sub_11B98D0; meaning unknown.
  kUnknown728 = 728,
  // sub_838FD0; meaning unknown.
  kUnknown731 = 731,
  // sub_838DD0; meaning unknown.
  kUnknown732 = 732,
  // sub_824B20; meaning unknown.
  kUnknown735 = 735,
  // sub_824BC0; meaning unknown.
  kUnknown737 = 737,
  // CField_Piranha::Init 0x824EE0; KMST CP_PiranhaPrepare (same sender).
  kPiranhaPrepare = 738,
  // sub_DAA860; meaning unknown.
  kUnknown741 = 741,
  // sub_DAA860; meaning unknown.
  kUnknown742 = 742,
  // sub_DAA860; meaning unknown.
  kUnknown743 = 743,
  // CField_FallingStone::Update 0x7F00B0; meaning unknown.
  kUnknownField_FallingStone746 = 746,
  // OnObtacleAtomHitUser 0x7F0540; KMST CP_FallingStoneHpInfo.
  kFallingStoneHpInfo = 747,
  // CField_FallingStone::Init 0x7F11F0; KMST CP_FallingStonePrepare.
  kFallingStonePrepare = 748,
  // CField_Battlefield::OnMobHitUser 0x7D5B00; KMST CP_BattleFieldDamage.
  kBattleFieldDamage = 751,
  // CUIBossArenaSelect::OnBtnSelectBoss 0xE1F4A0; meaning unknown.
  kUnknownUIBossArenaSelect754 = 754,
  // sub_E1D930; KMST CP_BossArenaSelectDifficulty (same caller).
  kBossArenaSelectDifficulty = 756,
  // CUIBossArenaSelect::OnBtnReady 0xE1D7E0; KMST CP_BossArenaSelectConfirm.
  kBossArenaSelectConfirm = 757,
  // sub_DAA860; meaning unknown.
  kUnknown760 = 760,
  // sub_879F50; KMST CP_FieldAttackObjPushAct (encodes).
  kFieldAttackObjPushAct = 762,
  // sub_790DB0; meaning unknown.
  kUnknown763 = 763,
  // CUISoulDungeon::OnMouseButton 0x1278AC0; KMST CP_SoulItemUse (same sender).
  kSoulItemUse = 765,
  // sub_1274110; KMST CP_SoulItemUseVote (order).
  kSoulItemUseVote = 766,
  // OnButtonClicked 0x127C0B0; KMST CP_SoulDungeon_Summon_SoulBoss.
  kSoulDungeonSummonSoulBoss = 767,
  // OnMobHitUser 0x85D7E0; KMST CP_SpaceMoonRabbitDamage.
  kSpaceMoonRabbitDamage = 771,
  // sub_FE5D70; meaning unknown.
  kUnknown774 = 774,
  // sub_FE5D70; meaning unknown.
  kUnknown775 = 775,
  // sub_86F0E0; meaning unknown.
  kUnknown778 = 778,
  // sub_8753D0; meaning unknown.
  kUnknown779 = 779,
  // sub_86BCB0; meaning unknown.
  kUnknown781 = 781,
  // sub_86BCB0; meaning unknown.
  kUnknown782 = 782,
  // CField_HundredOXQuiz::ModifyRectEvent 0x802980; KMST CP_HOxQuizSelected.
  kHOxQuizSelected = 785,
  // sub_862F50; meaning unknown.
  kUnknownUIMissionRps788 = 788,
  // CUIMissionRps::OnResult 0x862C10; KMST CP_SPRpsGameAnswer (same sender).
  kSPRpsGameAnswer = 789,
  // CUIMissionRps_OnButtonClicked 0x863200; meaning unknown.
  kUnknownUIMissionRps790 = 790,
  // sub_8504D0; meaning unknown.
  kUnknown793 = 793,
  // CField_SideScrollFlyShooting_OnKey 0x8506F0; meaning unknown.
  kUnknownField794 = 794,
  // CField_SideScrollFlyShooting_OnMouseButton 0x850230; meaning unknown.
  kUnknownField795 = 795,
  // sub_88ABB0; meaning unknown.
  kUnknown798 = 798,
  // sub_88ABB0; meaning unknown.
  kUnknown799 = 799,
  // sub_897460; meaning unknown.
  kUnknownUIStarPlanetHundredRps800 = 800,
  // sub_885550; meaning unknown.
  kUnknown801 = 801,
  // CUIStarPlanetGroupDance_OnButtonClicked 0x885470; meaning unknown.
  kUnknownUIStarPlanetGroupDance802 = 802,
  // sub_7F4200; meaning unknown.
  kUnknown804 = 804,
  // sub_7F4200; meaning unknown.
  kUnknown805 = 805,
  // sub_F8EC80; meaning unknown.
  kUnknown807 = 807,
  // CVoyageField_SendCommerciOutRequest0 0x84B980; v176 COMMERCI_OUT_REQUEST.
  kCommerciOutRequest = 808,
  // sub_826480; meaning unknown.
  kUnknown809 = 809,
  // sub_131D7F0; meaning unknown.
  kUnknown812 = 812,
  // sub_131D890; meaning unknown.
  kUnknown813 = 813,
  // sub_867320; meaning unknown.
  kUnknown815 = 815,
  // sub_5BA6D0; meaning unknown.
  kUnknownWvsApp820 = 820,
  // sub_5BCC10; meaning unknown.
  kUnknown821 = 821,
  // sub_5C8110; meaning unknown.
  kUnknown822 = 822,
  // sub_5BE0D0; meaning unknown.
  kUnknown824 = 824,
  // sub_5DEA50; meaning unknown.
  kUnknown825 = 825,
  // sub_5DEA50; meaning unknown.
  kUnknown826 = 826,
  // sub_5BD580; meaning unknown.
  kUnknown827 = 827,
  // sub_5C71E0; meaning unknown.
  kUnknown828 = 828,
  // sub_5BAA20; meaning unknown.
  kUnknown829 = 829,
  // sub_5BD980; meaning unknown.
  kUnknown830 = 830,
  // sub_11B20F0; meaning unknown.
  kUnknown835 = 835,
  // 0x11B0430; meaning unknown.
  kUnknown836 = 836,
  // sub_11ADED0; meaning unknown.
  kUnknown837 = 837,
  // sub_11ADFF0; meaning unknown.
  kUnknown838 = 838,
  // sub_608580; KMST CP_RequestClassCompetitionAuthKey (same caller).
  kRequestClassCompetitionAuthKey = 843,
  // sub_14015B0; KMST CP_RequestWebBoardAuthKey (same caller).
  kRequestWebBoardAuthKey = 844,
  // CUIIronBox::OnClickGet 0x100D340; KMST CP_IronBoxEvent (same sender).
  kIronBoxEvent = 845,
  // CUIGoldHammer_OnButtonClicked 0xF93430; KMST CP_GoldHammerRequest.
  kGoldHammerRequest = 847,
  // CUIGoldHammer::Update 0xF91810; meaning unknown.
  kUnknownUIGoldHammer848 = 848,
  // sub_F919F0; meaning unknown.
  kUnknown849 = 849,
  // sub_584D70; meaning unknown.
  kUnknownUIBattleRecord852 = 852,
  // CMonsterFarm::SendInsertObject 0xB31430; KMST CP_InsertFarmObject.
  kInsertFarmObject = 855,
  // CMonsterFarm::DeleteObject 0xB2E400; KMST CP_DeleteFarmObject (order).
  kDeleteFarmObject = 856,
  // CMonsterFarm::InsertRoadTile 0xB24B90; KMST CP_InsertFarmTile.
  kInsertFarmTile = 857,
  // CMonsterFarm::DeleteRoadTile 0xB24D90; KMST CP_DeleteFarmTile.
  kDeleteFarmTile = 858,
  // CMonsterFarm::OpenShopUI 0xB26CC0; KMST CP_TransferFarmField (same sender).
  kTransferFarmField = 859,
  // CUIFarmShop::ProcessBuyObject 0xF7C5E0; KMST CP_BuyFarmObject (order).
  kBuyFarmObject = 860,
  // CUIObjectContext::OnButtonClicked 0xF33D60; KMST CP_SelFarmObject.
  kSelFarmObject = 861,
  // CUIFarmShop::ProcessBuyObject 0xF7C5E0; KMST CP_MyHouseUpgrade (order).
  kMyHouseUpgrade = 862,
  // CUIConsole::TryChatMsgSlash 0xF083B0; KMST CP_FarmAdminCommand.
  kFarmAdminCommand = 863,
  // sub_F6DD40; KMST CP_RequestQuestComplete (order).
  kRequestQuestComplete = 864,
  // sub_F705E0; KMST CP_CheckFarmName (order).
  kCheckFarmName = 865,
  // CMonsterFarm::UpdateAutoHarvest 0xB2E260; KMST CP_RequestInteractObject.
  kRequestInteractObject = 866,
  // CUIFarmInvenBar::ProcessConsumeItem 0xF30C80; KMST CP_RequestConsumeObject.
  kRequestConsumeObject = 867,
  // CMonsterFarm::ProcessQuestIcon 0xB27230; KMST CP_RequestClickNpc.
  kRequestClickNpc = 868,
  // CUIFarmLabortory::OnMouseButton 0xF4A5A0; KMST CP_RequestRandomFarm.
  kRequestRandomFarm = 869,
  // CUIFarmChat_OnButtonClicked 0xF06A60; KMST CP_RequestFarmVisit (order).
  kRequestFarmVisit = 870,
  // CUIFarmChat_OnButtonClicked 0xF06A60; KMST CP_RequestAddFarmFriend (order).
  kRequestAddFarmFriend = 871,
  // 0xF351B0; KMST CP_FarmInGameFriendRequest.
  kFarmInGameFriendRequest = 872,
  // 0xF351B0; KMST CP_RequestDeleteFarmFriend.
  kRequestDeleteFarmFriend = 873,
  // sub_F2AB80; KMST CP_RequestAddBlackList (order).
  kRequestAddBlackList = 874,
  // 0xF351B0; KMST CP_RequestDeleteBlackList.
  kRequestDeleteBlackList = 875,
  // CUIFarmTargetContext_OnButtonClicked 0xF351B0; KMST CP_RequestFarmInfoUI.
  kRequestFarmInfoUI = 876,
  // sub_F702D0; KMST CP_CheckFarmNameByConsume (order).
  kCheckFarmNameByConsume = 877,
  // CUIFarmProfile_OnButtonClicked 0xF32C90; KMST CP_RequestAutoHarvest.
  kRequestAutoHarvest = 878,
  // CUIFarmProfile_OnButtonClicked 0xF32C90; KMST CP_RequestSoulRecharge.
  kRequestSoulRecharge = 879,
  // sub_F2AB80; KMST CP_RequestTranferFarmByName (order).
  kRequestTranferFarmByName = 880,
  // sub_B32E30; KMST CP_MyFarmMonsterRequest (order).
  kMyFarmMonsterRequest = 881,
  // CUIFarmFusion::OnButtonClicked 0xF3B390; KMST CP_FarmMonsterCombine.
  kFarmMonsterCombine = 882,
  // CMonsterFarm::OnConsumeObject 0xB302E0; KMST CP_FarmMonsterSetNameRequest.
  kFarmMonsterSetNameRequest = 883,
  // CMonsterFarm::ProcessMonsterCare 0xB20DF0; KMST CP_FarmMonsterCare.
  kFarmMonsterCare = 884,
  // CMonsterFarm::ProcessMonsterPlay 0xB20FF0; KMST CP_FarmMonsterPlay.
  kFarmMonsterPlay = 885,
  // sub_B227E0; KMST CP_FarmMonsterRelease (order).
  kFarmMonsterRelease = 886,
  // OnButtonClicked 0xF56740; KMST CP_FarmMonsterSearchRequest.
  kFarmMonsterSearchRequest = 887,
  // SendMonsterPosition 0x759B00; KMST CP_FarmMonsterPosRecode.
  kFarmMonsterPosRecode = 888,
  // sub_B20680; KMST CP_FarmMonsterLockerRequest (order).
  kFarmMonsterLockerRequest = 889,
  // sub_B31C50; KMST CP_FarmMonsterLifeExtend (order).
  kFarmMonsterLifeExtend = 890,
  // CUIFarmProfile::OnMouseButton 0xF325E0; KMST CP_PhotoUpdate (order).
  kPhotoUpdate = 891,
  // CFarmUser::GetPhoto 0x77CCE0; KMST CP_PhotoGetRequest (same sender).
  kPhotoGetRequest = 892,
  // sub_F66220; KMST CP_MyHomeSendNoticeRequest (order).
  kMyHomeSendNoticeRequest = 893,
  // sub_777820; KMST CP_MyHomeLoadMainLogRequest (order).
  kMyHomeLoadMainLogRequest = 894,
  // sub_F60BB0; KMST CP_MyHomeDeleteLogRequest (order).
  kMyHomeDeleteLogRequest = 895,
  // CFarmChatMan::SendChatMsgFarmWhisper 0x749820; KMST CP_FarmWhisper.
  kFarmWhisper = 896,
  // sub_F47420; KMST CP_FarmGroupMessage (order).
  kFarmGroupMessage = 897,
  // sub_74D470; KMST CP_RequestFarmFriendRecommend (order).
  kRequestFarmFriendRecommend = 898,
  // sub_779710; KMST CP_FarmRequestInGameInfoSet (order).
  kFarmRequestInGameInfoSet = 899,
  // CUIFarmProfile::OnMouseButton 0xF325E0; KMST CP_FarmRequestInGameInfoMod.
  kFarmRequestInGameInfoMod = 900,
  // CFarmUser::SendRequestFriendInfo 0x777B20; KMST CP_RequestFarmFriendInfo.
  kRequestFarmFriendInfo = 901,
  // sub_F36250; meaning unknown.
  kUnknown903 = 903,
  // sub_901860; meaning unknown.
  kUnknown910 = 910,
  // sub_9018E0; meaning unknown.
  kUnknown911 = 911,
  // sub_901B80; meaning unknown.
  kUnknown912 = 912,
  // sub_1059AF0; meaning unknown.
  kUnknown917 = 917,
  // sub_11C0BA0; meaning unknown.
  kUnknown918 = 918,
  // sub_11B60C0; meaning unknown.
  kUnknown919 = 919,
  // sub_F82A00; meaning unknown.
  kUnknown920 = 920,
  // sub_13FE290; meaning unknown.
  kUnknown922 = 922,
  // CUICommerce_SendShipmentRequest 0x11C6AE0; v176 COMMERCI_WARP.
  kCommerciWarp = 923,
  // sub_1056D20; meaning unknown.
  kUnknown924 = 924,
  // sub_16FFBA0; meaning unknown.
  kUnknown925 = 925,
  // sub_E59EC0; meaning unknown.
  kUnknown926 = 926,
  // sub_1418CF0; meaning unknown.
  kUnknown927 = 927,
  // sub_EC69C0; meaning unknown.
  kUnknown928 = 928,
  // COutPacket::COutPacket 0xBA3E70; meaning unknown.
  kUnknownWvsContext2147483647 = 2147483647,
};

enum class Server : int32_t {
  // Not found in CLogin::OnPacket 0x9E18F0.
  kAuthServer = kUnknownOpcode,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCheckPasswordResult 0x9DD2B0.
  kCheckPasswordResult = 0,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnSetAccountResult 0x9D4B80.
  kSetAccountResult = 5,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnCheckPinCodeResult 0x9DB3B0.
  kCheckPinCodeResult = 7,
  // CLogin::OnPacket 0x9E18F0 -> CLogin_OnUpdatePinCodeResult 0x9CF4F0.
  kUpdatePinCodeResult = 8,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnWorldInformation 0x9D8650.
  kWorldInformation = 9,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnLatestConnectedWorld 0x9CEF90.
  kLatestConnectedWorld = 28,
  // Not named yet; CLogin::OnPacket cases 1, 4-8 are unnamed handlers.
  kCheckUserLimitResult = kUnknownOpcode,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnSelectWorldResult 0x9DF240.
  kSelectWorldResult = 10,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnSelectCharacterResult 0x9E0480.
  kSelectCharacterResult = 11,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCheckDuplicatedIDResult 0x9D41F0.
  kCheckDuplicatedIDResult = 12,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnCreateNewCharacterResult 0x9D8AD0.
  kCreateNewCharacterResult = 13,
  // CLogin::OnPacket 0x9E18F0 -> CLogin::OnDeleteCharacterResult 0x9DFEF0.
  kDeleteCharacterResult = 14,
  // ProcessPacket 0x612E90 trace -> CClientSocket_OnCheckAliveAck 0x612C70.
  kAliveReq = 34,
  // ProcessPacket 0x612E90 VM (emulated): accepts tid ^ 0x33 ^ 0x17.
  kPrivateServerAuth = 23,
  // CStage::OnPacket 0xCF8720 -> CStage::OnSetField 0xCF6240.
  kSetField = 362,
};

}  // namespace opcode

constexpr bool IsKnown(opcode::Client opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

constexpr bool IsKnown(opcode::Server opcode) {
  return static_cast<int32_t>(opcode) >= 0 &&
         static_cast<int32_t>(opcode) <= 0xFFFF;
}

[[nodiscard]] std::string_view OpcodeName(opcode::Client opcode);
[[nodiscard]] std::string_view OpcodeName(opcode::Server opcode);

}  // namespace lonems::net

#endif  // LONEMS_NET_OPCODES_H_
