cat > /mnt/user-data/outputs/pause-gamemode-switcher/src/main.cpp << 'EOF'
#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/UILayer.hpp>
#include <cmath>

using namespace geode::prelude;

namespace {
	// ---------- Gamemodes ----------
	enum class Mode : int {
		Cube, Ship, Ball, UFO, Wave, Robot, Spider, Swing
	};

	struct ModeEntry {
		Mode mode;
		char const* name;
	};

	constexpr ModeEntry MODES[] = {
		{ Mode::Cube,   "Cube"   },
		{ Mode::Ship,   "Ship"   },
		{ Mode::Ball,   "Ball"   },
		{ Mode::UFO,    "UFO"    },
		{ Mode::Wave,   "Wave"   },
		{ Mode::Robot,  "Robot"  },
		{ Mode::Spider, "Spider" },
		{ Mode::Swing,  "Swing"  },
	};

	char const* modeName(Mode m) {
		for (auto const& e : MODES) {
			if (e.mode == m) return e.name;
		}
		return "?";
	}

	bool isCube(PlayerObject* p) {
		return !(p->m_isShip || p->m_isBall || p->m_isBird || p->m_isDart
			|| p->m_isRobot || p->m_isSpider || p->m_isSwing);
	}

	bool isActive(PlayerObject* p, Mode m) {
		if (!p) return false;
		switch (m) {
			case Mode::Cube:   return isCube(p);
			case Mode::Ship:   return p->m_isShip;
			case Mode::Ball:   return p->m_isBall;
			case Mode::UFO:    return p->m_isBird;
			case Mode::Wave:   return p->m_isDart;
			case Mode::Robot:  return p->m_isRobot;
			case Mode::Spider: return p->m_isSpider;
			case Mode::Swing:  return p->m_isSwing;
		}
		return false;
	}

	// Turns off whichever vehicle/mode the player is currently in (back to cube).
	void leaveCurrentMode(PlayerObject* p) {
		if (p->m_isShip)   p->toggleFlyMode(false, false);
		if (p->m_isBall)   p->toggleRollMode(false, false);
		if (p->m_isBird)   p->toggleBirdMode(false, false);
		if (p->m_isDart)   p->toggleDartMode(false, false);
		if (p->m_isRobot)  p->toggleRobotMode(false, false);
		if (p->m_isSpider) p->toggleSpiderMode(false, false);
		if (p->m_isSwing)  p->toggleSwingMode(false, false);

		// If something is still stuck on, fall back to the game's own icon reset.
		if (!isCube(p)) {
			p->resetPlayerIcon();
		}
	}

	bool tryEnable(PlayerObject* p, Mode m, bool noEffects) {
		switch (m) {
			case Mode::Cube:   break; // already cube after leaving
			case Mode::Ship:   p->toggleFlyMode(true, noEffects);    break;
			case Mode::Ball:   p->toggleRollMode(true, noEffects);   break;
			case Mode::UFO:    p->toggleBirdMode(true, noEffects);   break;
			case Mode::Wave:   p->toggleDartMode(true, noEffects);   break;
			case Mode::Robot:  p->toggleRobotMode(true, noEffects);  break;
			case Mode::Spider: p->toggleSpiderMode(true, noEffects); break;
			case Mode::Swing:  p->toggleSwingMode(true, noEffects);  break;
		}
		return isActive(p, m);
	}

	// Returns true if the player ended up in the requested mode.
	bool enterMode(PlayerObject* p, Mode m) {
		if (!p) return false;
		if (isActive(p, m)) return true;

		leaveCurrentMode(p);

		if (tryEnable(p, m, false)) return true;
		// Second attempt with effects skipped.
		return tryEnable(p, m, true);
	}

	// ---------- Speed ----------
	// The values are the game's internal player speeds for each speed portal.
	struct SpeedEntry {
		char const* name;
		float value;
	};

	constexpr SpeedEntry SPEEDS[] = {
		{ "0.5x", 0.7f },
		{ "1x",   0.9f },
		{ "2x",   1.1f },
		{ "3x",   1.3f },
		{ "4x",   1.6f },
	};

	bool isSpeed(PlayerObject* p, float value) {
		return p && std::abs(p->m_playerSpeed - value) < 0.01f;
	}

	void setSpeed(PlayerObject* p, float value) {
		if (p) p->m_playerSpeed = value;
	}

	// ---------- Gravity ----------
	void setGravity(PlayerObject* p, bool flipped) {
		if (p && p->m_isUpsideDown != flipped) {
			p->flipGravity(flipped, false);
		}
	}

	// ---------- Helpers ----------
	template <class F>
	void forEachPlayer(PlayLayer* pl, F&& fn) {
		fn(pl->m_player1);
		if (pl->m_gameState.m_isDualMode) {
			fn(pl->m_player2);
		}
	}

	// Returns the PlayLayer if changes are allowed right now, otherwise nullptr.
	PlayLayer* getEditablePlayLayer() {
		auto pl = PlayLayer::get();
		if (!pl) return nullptr;

		if (Mod::get()->getSettingValue<bool>("practice-only") && !pl->m_isPracticeMode) {
			Notification::create(
				"Turn on practice mode to use this",
				NotificationIcon::Warning
			)->show();
			return nullptr;
		}
		return pl;
	}

	// Sets the opacity of a node and everything inside it.
	void setOpacityRecursive(CCNode* node, unsigned char opacity) {
		if (!node) return;
		if (auto rgba = typeinfo_cast<CCRGBAProtocol*>(node)) {
			rgba->setOpacity(opacity);
		}
		if (auto children = node->getChildren()) {
			for (auto child : CCArrayExt<CCNode*>(children)) {
				setOpacityRecursive(child, opacity);
			}
		}
	}

	// floating = true makes the 50% opacity gameplay version.
	CCMenuItemSpriteExtra* makeModesButton(CCObject* target, SEL_MenuHandler callback, bool floating) {
		auto spr = ButtonSprite::create(
			"Modes", 60, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.6f
		);
		if (floating) {
			setOpacityRecursive(spr, 127);
		}
		return CCMenuItemSpriteExtra::create(spr, target, callback);
	}
}

class ModePopup : public Popup {
protected:
	void addLabel(char const* text, float y) {
		auto label = CCLabelBMFont::create(text, "goldFont.fnt");
		label->setScale(0.5f);
		m_mainLayer->addChildAtPosition(label, Anchor::Center, { 0.f, y });
	}

	void addButton(
		char const* text, int width, bool active, int tag,
		SEL_MenuHandler callback, CCPoint pos
	) {
		auto spr = ButtonSprite::create(
			text, width, true, "bigFont.fnt",
			active ? "GJ_button_02.png" : "GJ_button_01.png",
			30.f, 0.55f
		);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, callback);
		btn->setTag(tag);
		m_buttonMenu->addChildAtPosition(btn, Anchor::Center, pos);
	}

	bool init() {
		if (!Popup::init(360.f, 240.f)) return false;

		this->setTitle("Gamemode Swapper");

		auto pl = PlayLayer::get();
		PlayerObject* p1 = pl ? pl->m_player1 : nullptr;

		// --- Gamemodes (2 rows of 4) ---
		this->addLabel("Gamemode", 84.f);
		for (size_t i = 0; i < std::size(MODES); ++i) {
			int col = static_cast<int>(i) % 4;
			int row = static_cast<int>(i) / 4;
			float x = (col - 1.5f) * 84.f;
			float y = 62.f - row * 36.f;
			this->addButton(
				MODES[i].name, 76, isActive(p1, MODES[i].mode),
				static_cast<int>(MODES[i].mode),
				menu_selector(ModePopup::onMode), { x, y }
			);
		}

		// --- Speed (1 row of 5) ---
		this->addLabel("Speed", 2.f);
		for (size_t i = 0; i < std::size(SPEEDS); ++i) {
			float x = (static_cast<int>(i) - 2.f) * 64.f;
			this->addButton(
				SPEEDS[i].name, 56, isSpeed(p1, SPEEDS[i].value),
				static_cast<int>(i),
				menu_selector(ModePopup::onSpeed), { x, -20.f }
			);
		}

		// --- Gravity (Normal / Flipped) ---
		this->addLabel("Gravity", -48.f);
		this->addButton(
			"Normal", 90, p1 && !p1->m_isUpsideDown, 0,
			menu_selector(ModePopup::onGravity), { -50.f, -70.f }
		);
		this->addButton(
			"Flipped", 90, p1 && p1->m_isUpsideDown, 1,
			menu_selector(ModePopup::onGravity), { 50.f, -70.f }
		);

		return true;
	}

	void onMode(CCObject* sender) {
		auto pl = getEditablePlayLayer();
		if (!pl) return;

		auto mode = static_cast<Mode>(static_cast<CCNode*>(sender)->getTag());

		bool allOk = true;
		forEachPlayer(pl, [&](PlayerObject* p) {
			if (!enterMode(p, mode)) allOk = false;
		});

		// Written to the Geode log so problems can be diagnosed.
		auto p1 = pl->m_player1;
		log::info(
			"Swap to {}: ok={} | ship={} ball={} ufo={} wave={} robot={} spider={} swing={}",
			modeName(mode), allOk,
			p1->m_isShip, p1->m_isBall, p1->m_isBird, p1->m_isDart,
			p1->m_isRobot, p1->m_isSpider, p1->m_isSwing
		);

		if (!allOk) {
			Notification::create(
				std::string("Couldn't switch to ") + modeName(mode),
				NotificationIcon::Error
			)->show();
			return; // keep the menu open so another mode can be tried
		}

		this->onClose(nullptr);
	}

	void onSpeed(CCObject* sender) {
		auto pl = getEditablePlayLayer();
		if (!pl) return;

		size_t idx = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
		if (idx >= std::size(SPEEDS)) return;

		float value = SPEEDS[idx].value;
		forEachPlayer(pl, [value](PlayerObject* p) { setSpeed(p, value); });

		this->onClose(nullptr);
	}

	void onGravity(CCObject* sender) {
		auto pl = getEditablePlayLayer();
		if (!pl) return;

		bool flipped = static_cast<CCNode*>(sender)->getTag() == 1;
		forEachPlayer(pl, [flipped](PlayerObject* p) { setGravity(p, flipped); });

		this->onClose(nullptr);
	}

public:
	static ModePopup* create() {
		auto ret = new ModePopup();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

// Pause menu: the button is always here, full opacity.
class $modify(ModesPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto winSize = CCDirector::get()->getWinSize();

		auto menu = CCMenu::create();
		menu->setID("gamemode-menu"_spr);
		menu->setPosition({ 0.f, 0.f });

		auto btn = makeModesButton(this, menu_selector(ModesPauseLayer::onOpenModes), false);
		btn->setID("gamemode-button"_spr);
		// Top-right corner. Tweak these numbers to move the button.
		btn->setPosition({ winSize.width - 45.f, winSize.height - 25.f });

		menu->addChild(btn);
		this->addChild(menu, 10);
	}

	void onOpenModes(CCObject*) {
		if (auto popup = ModePopup::create()) {
			popup->show();
		}
	}
};

// Gameplay: a floating 50% opacity button (can be hidden in the mod settings).
class $modify(GamemodeUILayer, UILayer) {
	bool init(GJBaseGameLayer* gameLayer) {
		if (!UILayer::init(gameLayer)) return false;

		// Only in real levels (not the editor).
		if (!typeinfo_cast<PlayLayer*>(gameLayer)) return true;
		if (!Mod::get()->getSettingValue<bool>("show-in-gameplay")) return true;

		auto winSize = CCDirector::get()->getWinSize();

		auto menu = CCMenu::create();
		menu->setID("gamemode-hover-menu"_spr);
		menu->setPosition({ 0.f, 0.f });

		auto btn = makeModesButton(this, menu_selector(GamemodeUILayer::onOpenModes), true);
		btn->setID("gamemode-hover-button"_spr);
		// Top-left corner. Tweak these numbers to move the button.
		btn->setPosition({ 50.f, winSize.height - 40.f });

		menu->addChild(btn);
		this->addChild(menu, 100);

		return true;
	}

	void onOpenModes(CCObject*) {
		// Pause first so the level doesn't keep running behind the menu.
		if (auto pl = PlayLayer::get()) {
			pl->pauseGame(false);
		}
		if (auto popup = ModePopup::create()) {
			popup->show();
		}
	}
};
EOF
cat > /mnt/user-data/outputs/pause-gamemode-switcher/mod.json << 'EOF'
{
	"geode": "6.0.0",
	"gd": {
		"win": "2.2091",
		"android": "2.2091",
		"mac": "2.2091",
		"ios": "2.2091"
	},
	"version": "v1.1.0",
	"id": "mangoburger.pause-gamemode-switcher",
	"name": "Pause Gamemode Switcher",
	"developer": "Mangoburger",
	"description": "Swap your gamemode, speed and gravity from a floating button or the pause menu.",
	"settings": {
		"show-in-gameplay": {
			"type": "bool",
			"name": "Show Button During Gameplay",
			"description": "Shows a floating, semi-transparent Modes button while you play. The button is always available in the pause menu. Takes effect the next time you enter a level.",
			"default": true
		},
		"practice-only": {
			"type": "bool",
			"name": "Practice Mode Only",
			"description": "Only allow gamemode, speed and gravity changes while practice mode is on.",
			"default": false
		}
	}
}
EOF
cd /mnt/user-data/outputs && rm -f pause-gamemode-switcher.zip && zip -r pause-gamemode-switcher.zip pause-gamemode-switcher >/dev/null && grep -c "show-in-gameplay" pause-gamemode-switcher/src/main.cpp pause-gamemode-switcher/mod.json && python3 -c "import json;json.load(open('pause-gamemode-switcher/mod.json'));print('mod.json valid')"
