template <class Line, class Rule, class Footer, class PageNav>
void HitFeedbackMenuPaint(Line line, Rule rule, Footer footer, PageNav pageNav,
	COLORREF cTitle, COLORREF cSection, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust) {
	wchar_t buf[192]{};
	swprintf_s(buf, _countof(buf), UiText(UiId::HitFeedbackMenuTitle, L"命中反馈 (%d/%d)  v%s"),
		g_menuSub + 1, kHitFeedbackMenuPageCount, SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 42;
	const int lh = MenuDesignLineH();

	const auto toggle = [&](const wchar_t* label, bool on, COLORREF& color) {
		swprintf_s(buf, _countof(buf), label, MenuOnOff(on));
		color = MenuToggleRgb(on);
	};
	const auto packName = [](const char* channel, wchar_t (&name)[64]) {
		const int index = DlcIndexOfSelected(channel);
		const char* selected = DlcGetSelected(channel);
		const char* text = index >= 0 ? DlcChannelNameAt(channel, index) : nullptr;
		if (text && MultiByteToWideChar(CP_UTF8, 0, text, -1, name, _countof(name)) > 0) {
			for (auto& c : name) if (c == L'\u00B7') c = L' ';
			return;
		}
		const wchar_t* fallback = selected && selected[0]
			? (g_optFeedbackWorkshopRecovery && !HitFeedbackMenuCatalogRecoveryDone()
				? UiText(UiId::FeedbackStyleWaiting, L"等待素材加载") : UiText(UiId::FeedbackStyleMissing, L"未找到素材"))
			: UiText(UiId::StyleOff, L"关");
		wcsncpy_s(name, fallback, _TRUNCATE);
	};

	for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
		const auto* item = HitFeedbackMenuItemAt(g_menuSub, digit);
		if (!item) break;
		const wchar_t* section = nullptr;
		switch (item->action) {
		case HitFeedbackMenuAction::ToggleSound:
			section = UiText(UiId::HitFeedbackGroupMain, L"—— 总设置 ——"); break;
		case HitFeedbackMenuAction::CycleCommonStyle:
			section = UiText(UiId::HitFeedbackPackSection, L"—— 素材包与特感反馈 ——"); break;
		case HitFeedbackMenuAction::OpenFeedbackPicker:
			if (digit == 1)
				section = UiText(UiId::HitFeedbackPackSection, L"—— 素材包与特感反馈 ——");
			break;
		case HitFeedbackMenuAction::OpenCfFeedback:
			section = UiText(UiId::HitFeedbackExtraSection, L"—— 独立反馈 ——"); break;
		case HitFeedbackMenuAction::CycleHitMode:
			section = UiText(UiId::HitFeedbackHitSection, L"—— 击中反馈 ——"); break;
		case HitFeedbackMenuAction::CycleBossHitTrigger:
			if (digit == 1)
				section = UiText(UiId::HitFeedbackHitSection, L"—— 击中反馈 ——");
			break;
		case HitFeedbackMenuAction::ToggleParticlePlatform:
			section = UiText(UiId::HitFeedbackOtherSection, L"—— 其他设置 ——"); break;
		default: break;
		}
		if (section) {
			if (digit != 1) y += 4;
			line(y, cSection, section);
			y += lh;
		}
		const wchar_t* label = UiText(item->labelId, item->label);
		const wchar_t* hint = nullptr;
		COLORREF color = cText;
		bool choice = false;
		buf[0] = 0;
		switch (item->action) {
		case HitFeedbackMenuAction::OpenFeedbackPicker:
		case HitFeedbackMenuAction::OpenCfFeedback:
		case HitFeedbackMenuAction::OpenDamageNumbers:
			wcsncpy_s(buf, label, _TRUNCATE);
			break;
		case HitFeedbackMenuAction::ToggleSound:
			toggle(label, g_optSound, color);
			break;
		case HitFeedbackMenuAction::ToggleInterruptSound:
			swprintf_s(buf, _countof(buf), label, g_optFeedbackInterruptSound
				? UiText(UiId::FeedbackSoundInterrupt, L"打断播放")
				: UiText(UiId::FeedbackSoundOverlap, L"叠加播放"));
			break;
		case HitFeedbackMenuAction::ToggleIcon:
			toggle(label, g_optIcon, color);
			break;
		case HitFeedbackMenuAction::AdjustVolume:
			swprintf_s(buf, _countof(buf), label, g_optSfxVol);
			choice = true;
			hint = UiText(UiId::Text_d3e32b3f, L"    只调命中反馈音效，不影响游戏音量/音乐音量");
			break;
		case HitFeedbackMenuAction::CycleCommonStyle:
		case HitFeedbackMenuAction::CycleSpecialStyle: {
			const bool common = item->action == HitFeedbackMenuAction::CycleCommonStyle;
			wchar_t name[64]{};
			packName(common ? "ci" : "si", name);
			swprintf_s(buf, _countof(buf), label, name);
			choice = true;
			if (!common) hint = UiText(UiId::Text_584a2c77, L"    关=关闭特感命中/击杀反馈，不跟普感");
			break;
		}
		case HitFeedbackMenuAction::CycleStreakWindow:
			if (g_feedbackStreakWindowSec > 0) swprintf_s(buf, _countof(buf), label, g_feedbackStreakWindowSec);
			else wcsncpy_s(buf, UiText(item->alternateLabelId, item->alternateLabel), _TRUNCATE);
			choice = true;
			hint = UiText(UiId::Text_cb0c7ca7, L"    超时从第一杀重计；无连杀档位的素材包不受影响");
			break;
		case HitFeedbackMenuAction::CycleHitMode: {
			const wchar_t* mode = g_optHitMode == 0 ? UiText(UiId::Text_4ab87984, L"【全部关闭】")
				: g_optHitMode == 1 ? UiText(UiId::Text_499b751d, L"【仅特感】") : UiText(UiId::Text_78a5ae16, L"【特感+普感】");
			swprintf_s(buf, _countof(buf), label, mode);
			choice = true;
			break;
		}
		case HitFeedbackMenuAction::ToggleHeadHit:
			toggle(label, g_optHitHead, color);
			hint = UiText(UiId::FeedbackHeadHitHint, L"    需要素材包配置 hit_head。本地服优先使用服务端命中部位，远端使用客户端估算。");
			break;
		case HitFeedbackMenuAction::CycleBossHitTrigger:
			swprintf_s(buf, _countof(buf), label,
				g_optBossHitActiveOnly ? UiText(UiId::BossHitRecentAttack, L"近期攻击 + 伤害") : UiText(UiId::BossHitAnyDamage, L"造成伤害"));
			hint = UiText(UiId::BossHitTriggerHint,
			L"    默认仅近期本地枪击或近战时触发，减少持续燃烧刷提示；切换为造成伤害可恢复原行为。不影响伤害数字和击杀反馈。");
			break;
		case HitFeedbackMenuAction::ToggleBloodSplat:
			toggle(label, g_optBloodSplat, color);
			hint = UiText(UiId::BloodSplatHint,
			L"    击中、击杀、刀杀和爆头击杀时播放血肉音。击中跟随击中反馈，击杀跟随击杀反馈。需要总音效。");
			break;
		case HitFeedbackMenuAction::ToggleFriendlyFire:
			toggle(label, g_optFf, color);
			break;
		case HitFeedbackMenuAction::ToggleSpecialVisual:
		case HitFeedbackMenuAction::ToggleSpecialSound: {
			const bool visual = item->action == HitFeedbackMenuAction::ToggleSpecialVisual;
			const bool separate = visual ? g_optSiVisual : g_optSiSound;
			swprintf_s(buf, _countof(buf), label,
				separate ? UiText(UiId::Text_ece2df2b, L"【使用特感专用素材】") : UiText(UiId::Text_a8730bf5, L"【使用当前普感素材】"));
			if (DlcIndexOfSelected("si") < 0) color = cMuted;
			if (!visual) hint = UiText(UiId::SiSoundEmptyHint, L"    所选来源没有声音时保持静音，不自动借用另一套");
			break;
		}
		case HitFeedbackMenuAction::ToggleSpecialKill:
			toggle(label, g_optKillFx, color);
			hint = UiText(UiId::Text_09e31d65, L"    空爆 / 断舌 / Crown 等");
			break;
		case HitFeedbackMenuAction::ToggleParticlePlatform: {
			const bool effective = HitFeedbackMenuParticlePlatformEffective();
			if (HitFeedbackMenuParticlePlatformCmdOverride() >= 0)
				swprintf_s(buf, _countof(buf), UiText(item->alternateLabelId, item->alternateLabel),
					MenuOnOff(effective), MenuOnOff(g_optSkeetoParticlePlatform));
			else
				toggle(label, effective, color);
			color = MenuToggleRgb(effective);
			hint = UiText(UiId::Text_b05fe064, L"    菜单保存默认值；启动项 -skeeto_particle_platform 1/0 仅覆盖本次启动");
			break;
		}
		case HitFeedbackMenuAction::CycleJsonLimit:
			swprintf_s(buf, _countof(buf), label, DlcStyleLimit());
			choice = true;
			hint = UiText(UiId::FeedbackJsonLimitHint,
			L"    默认 64，最高 512。修改后返回游戏主菜单生效，不在对局中重新扫描。");
			break;
		case HitFeedbackMenuAction::CycleParticleManifestLimit:
			swprintf_s(buf, _countof(buf), label, g_skeetoParticleManifestLimit);
			choice = true;
			hint = UiText(UiId::ParticleManifestLimitHint,
			L"    循环：16 / 32 / 48 / 64 / 96 / 128，默认 32。只统计 Skeeto 粒子清单，游戏启动时注册；修改后下次启动生效。平台关闭时不注册。");
			break;
		case HitFeedbackMenuAction::ToggleWorkshopRecovery:
			toggle(label, g_optFeedbackWorkshopRecovery, color);
			hint = UiText(UiId::FeedbackWorkshopRecoveryHint,
			L"    默认关闭。仅用于工坊订阅版很晚才挂上时再补读；本地 addons 不依赖此项。若游戏推迟工坊挂载，可能需返回游戏主菜单。");
			break;
		case HitFeedbackMenuAction::ToggleThrowVoice:
			if (g_optCfThrowVoice && !g_cfThrowVoiceReady.load(std::memory_order_relaxed)) {
				swprintf_s(buf, _countof(buf), label, UiText(UiId::FeedbackPickerMissingThrows, L"未就绪"));
				color = cMuted;
			} else {
				toggle(label, g_optCfThrowVoice, color);
			}
			hint = UiText(UiId::FeedbackThrowVoiceHint,
			L"    需选用支持投掷喊话的普感配音包；缺少对应语音时保留原声。");
			break;
		default:
			continue;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		if (choice) color = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		line(y, color, buf);
		y += lh;
		if (hint) y = SurfWrapDesign(y, cHint, hint, MenuHintGap());
		if (item->action == HitFeedbackMenuAction::OpenFeedbackPicker)
			y = SurfWrapDesign(y + 4, cHint, UiText(UiId::FeedbackPackLocalWarning,
				L"建议将 Skeeto 预设素材包的 VPK 放到 left4dead2\\addons\\，不要只靠 addons\\workshop\\ 中的工坊订阅版。"), MenuHintGap());
	}

	HitFeedbackMenuNoteBottom(y);
	footer();
	pageNav(kHitFeedbackMenuPageCount);
}
