#pragma once

#include "game/state/city/economyinfo.h"
#include "game/state/city/research.h"
#include "game/state/city/startingbaselayout.h"
#include "game/state/gameeventtypes.h"
#include "game/state/gametime.h"
#include "game/state/rules/city/organisationraid.h"
#include "game/state/shared/agent.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/xorshift.h"
#include <cstdint>
#include <list>
#include <map>
#include <mutex>
#include <vector>

namespace OpenApoc
{

class SerializationArchive;
class City;
class Base;
class GameEvent;
class AEquipmentType;
class VehicleType;
class FacilityType;
class DoodadType;
class VEquipmentType;
class VAmmoType;
class BaseLayout;
class HazardType;
class UFOGrowth;
class UFOIncursion;
class Vehicle;
class UfopaediaCategory;
class UfopaediaEntry;
class SceneryTileType;
class BattleMap;
class EquipmentSet;
class Battle;
class CityCommonImageList;
class CityCommonSampleList;
class BattleCommonImageList;
class BattleCommonSampleList;
class BattleMapPartType;
class EventMessage;
class DamageType;
class Building;
class BuildingFunction;
class UFOMissionPreference;

static const int MAX_MESSAGES = 50;
static const bool UPDATE_EVERY_TICK = false;

// Schema version of the save format itself (header field written by GameState::serialize() /
// read by GameState::deserialize(), independent of any single member's value). Saves written
// before this field existed are treated as version 0.
//
// v2 marks the switch to a 180 TPS game clock (TICKS_MULTIPLIER 4 -> 5). Existing player
// saves must keep working, so
// GameState::migrateSaveFormat() rescales every tick-denominated field below v2 by 5/4 rather
// than rejecting the save - see its own comment in gamestate.cpp for the full field inventory
// and how completeness was checked.
static const unsigned int CURRENT_SAVE_FORMAT_VERSION = 2;

// Version stamp carried by generated gamestate data (baked in by the extractors), distinct from
// the save format version above: this tells a future load-time rescale whether a piece of
// gamestate content (eg baked tick-denominated values) was produced by the current extractors or
// is left over from before they last changed. Data without this field defaults to 0.
//
// v2 marks data baked under TICKS_MULTIPLIER==5 (180 TPS): AEquipmentType/VEquipmentType
// fire_delay/projectile_delay/stunTicks and Organisation::recurring_missions time/
// minIntervalRepeat/maxIntervalRepeat are all baked pre-multiplied by the vanilla-to-ticks
// ratio, either by the extractors (extract_agent_equipment.cpp, extract_vehicle_equipment.cpp,
// extract_organisations.cpp - all already parametric on VANILLA_TO_TICKS/TICKS_PER_MINUTE/
// TICKS_PER_SECOND, so re-running them needs no code change) or by hand in common_patch XML
// overrides. GameState::deserialize() rescales these fields by 5/4 whenever dataVersion is below
// this, so gamestate content baked (or hand-edited) before the flip keeps working without
// re-extraction.
static const unsigned int CURRENT_BAKED_DATA_VERSION = 2;

class GameScore
{
  public:
	int tacticalMissions = 0;
	int researchCompleted = 0;
	int alienIncidents = 0;
	int craftShotDownUFO = 0;
	int craftShotDownXCom = 0;
	int incursions = 0;
	int cityDamage = 0;

	int getTotal() const;
	void reset();
	//	UString getText();
};

class GameState : public std::enable_shared_from_this<GameState>
{
  public:
	StateRefMap<VehicleType> vehicle_types;
	StateRefMap<Organisation> organisations;
	StateRefMap<FacilityType> facility_types;
	StateRefMap<DoodadType> doodad_types;
	StateRefMap<VEquipmentType> vehicle_equipment;
	StateRefMap<VAmmoType> vehicle_ammo;
	StateRefMap<BaseLayout> base_layouts;
	StateRefMap<UFOGrowth> ufo_growth_lists;
	StateRefMap<UFOMissionPreference> ufo_mission_preference;
	StateRefMap<UFOIncursion> ufo_incursions;
	StateRefMap<Base> player_bases;
	// buildings must be declared before cities so that buildings outlive
	// the City::buildings vector<StateRef<Building>> cached sp<> pointers
	// during GameState destruction (members are destroyed in reverse order).
	StateRefMap<Building> buildings;
	StateRefMap<City> cities;
	StateRefMap<SceneryTileType> scenery_tile_types;
	StateRefMap<Vehicle> vehicles;
	std::set<UString> vehiclesDeathNote;
	StateRefMap<UfopaediaCategory> ufopaedia;
	StateRefMap<UfopaediaEntry> ufopaedia_entries;
	ResearchState research;
	StateRefMap<BattleMap> battle_maps;
	StateRefMap<HazardType> hazard_types;
	StateRefMap<DamageModifier> damage_modifiers;
	StateRefMap<DamageType> damage_types;
	StateRefMap<AEquipmentType> agent_equipment;
	StateRefMap<EquipmentSet> equipment_sets;
	StateRefMap<BuildingFunction> building_functions;
	sp<Battle> current_battle;
	sp<CityCommonImageList> city_common_image_list;
	sp<CityCommonSampleList> city_common_sample_list;
	sp<BattleCommonImageList> battle_common_image_list;
	sp<BattleCommonSampleList> battle_common_sample_list;

	// Loaded temporarily for the duration of the battle
	StateRefMap<BattleUnitImagePack> battle_unit_image_packs;
	StateRefMap<BattleUnitAnimationPack> battle_unit_animation_packs;
	StateRefMap<BattleMapPartType> battleMapTiles;

	std::list<EventMessage> messages;
	std::list<EventMessage> cityMessages;

	int baseIndex = 1;
	int difficulty = 0;
	bool fundingTerminated = false;
	bool firstDetection = false;
	uint64_t nextInvasion = 0;
	// Baked-data version stamp, see CURRENT_BAKED_DATA_VERSION. Set by the extractors when they
	// generate gamestate content; 0 means the data predates this field (hand-edited patches
	// inherit whatever value the state already had when they were loaded on top of it).
	uint64_t dataVersion = 0;

	StateRefMap<AgentType> agent_types;
	StateRefMap<AgentBodyType> agent_body_types;
	StateRefMap<AgentEquipmentLayout> agent_equipment_layouts;
	StateRefMap<Agent> agents;
	std::set<UString> agentsDeathNote;
	AgentGenerator agent_generator;
	OrganisationRaid organisation_raid_rules;

	std::vector<std::pair<int, int>> weekly_rating_rules;
	std::map<AgentType::Role, int> agent_salary;
	std::map<AgentType::Role, int> agent_fired_penalty;

	std::map<AgentType::Role, unsigned> initial_agents;
	std::map<UString, unsigned> initial_facilities;
	std::list<std::list<StateRef<AEquipmentType>>> initial_agent_equipment;
	std::list<std::pair<StateRef<VehicleType>, std::list<StateRef<VEquipmentType>>>>
	    initial_vehicles;
	std::list<std::pair<StateRef<VEquipmentType>, int>> initial_vehicle_equipment;
	std::list<std::pair<StateRef<VAmmoType>, int>> initial_vehicle_ammo;
	std::map<UString, int> initial_base_agent_equipment;
	std::map<int, std::list<std::pair<StateRef<AgentType>, Vec2<int>>>> initial_aliens;

	std::map<UString, EconomyInfo> economy;

	StateRef<Organisation> player;
	StateRef<Organisation> aliens;
	StateRef<Organisation> government;
	StateRef<Organisation> civilian;

	StateRef<City> current_city;
	StateRef<Base> current_base;

	std::vector<EquipmentTemplate> agentEquipmentTemplates;

	GameScore totalScore = {};
	GameScore weekScore = {};
	int previousWeekIncome = 0;
	int micronoidRainChance = 0;

	// Used to move events from battle to city and remember time

	GameTime gameTimeBeforeBattle = GameTime(0);
	StateRef<Building> missionLocationBattleBuilding;
	UString eventFromBattleText;
	GameEventType eventFromBattle = GameEventType::None;

	// Used to generate unique names, an incrementing ID for each object type (keyed by StateObject
	// prefix)
	std::mutex objectIdCountLock;
	std::map<UString, uint64_t> objectIdCount;

	GameState();
	~GameState();

	Xorshift128Plus<uint32_t> rng;

	UString getPlayerBalance() const;
	UString formatCurrency(int64_t amount) const;
	StateRef<Organisation> getOrganisation(const UString &orgID);
	const StateRef<Organisation> &getPlayer() const;
	StateRef<Organisation> getPlayer();
	const StateRef<Organisation> &getAliens() const;
	StateRef<Organisation> getAliens();
	const StateRef<Organisation> &getGovernment() const;
	StateRef<Organisation> getGovernment();
	const StateRef<Organisation> &getCivilian() const;
	StateRef<Organisation> getCivilian();

	// The time from game start in ticks
	GameTime gameTime;

	// high level api for loading game
	bool loadGame(const UString &path);

	// high level api for saving game
	// WARNING! Does not save metadata
	bool saveGame(const UString &path, bool pack = true, bool pretty = true);
	bool saveGameDelta(const UString &path, const GameState &reference, bool pack = true,
	                   bool pretty = true);

	// serializes gamestate to archive
	bool serialize(SerializationArchive *archive) const;
	// Serializes gamestate to archive with a reference (IE values the same as the reference are not
	// saved)
	bool serialize(SerializationArchive *archive, const GameState &reference) const;

	// deserializes gamestate from archive
	bool deserialize(SerializationArchive *archive);

	// Migration hook: called once by deserialize() right after the state has been loaded, with
	// the save-format version the state was loaded from (0 covers every save written before the
	// version field existed). Walks every live tick-denominated field in the state and rescales
	// it in place when fromVersion predates CURRENT_SAVE_FORMAT_VERSION. Defined in gamestate.cpp
	// (needs full definitions of most entity classes); see that definition's comment for the
	// full field inventory and how completeness was checked.
	void migrateSaveFormat(unsigned int fromVersion);

	// Rescales gamestate content baked under an older TICKS_MULTIPLIER, if dataVersion indicates
	// it is stale (see CURRENT_BAKED_DATA_VERSION). Called unconditionally by deserialize(),
	// independent of migrateSaveFormat() above - this covers ruleset/baked content (equipment
	// fire delays, organisation mission schedules), not live simulation progress, so it applies
	// equally to a fresh mod/starter load and to an old player save.
	void rescaleBakedTickData();

	// Called on a newly started Game to setup initial state that isn't serialized in (random
	// vehicle positions etc.) - it is not called
	void startGame();
	// Called after serializing in to hook up 'secondary' data (stuff that is derived from stuff
	// that is serialized but not serialized itself). This should also be called on starting a new
	// game after startGame()
	void initState();
	// Stub until we have actual mods
	void applyMods();

	void setCurrentCity(StateRef<City> city);

	// Validates gamestate, sanity checks for all the possible fuck-ups
	void validate();
	void validateResearch();
	void validateScenery();
	void validateAgentEquipment();

	void fillOrgStartingProperty();
	std::vector<StateRef<Building>> getStartingBaseBuildings() const;
	bool fillPlayerStartingProperty();
	StateRef<Building> pickStartingBaseBuilding();
	bool fillPlayerStartingProperty(const UString &buildingId,
	                                const StartingBasePlan *plan = nullptr);

  private:
	void grantPlayerStartingProperty(const sp<Base> &base);

  public:
	void invasion();

	// Returns true if we can go at turbo speed (see CityView's Speed5 tier).
	// Cannot be done if:
	// - there are any enemy units on the current map
	// - there are any projectiles on the current map
	bool canTurbo() const;

	// Immediately remove all dead objects.
	void cleanUpDeathNote();
	// Update progress
	void update(unsigned int ticks);

	void updateBeforeBattle();
	void updateAfterBattle();

	// nSeconds is how many game-seconds this call represents (see GameTime::secondsElapsed):
	// a single call to update() can now report several, so this does one pass over
	// buildings/vehicles/agents rather than being called nSeconds times.
	void updateEndOfSecond(unsigned int nSeconds);
	void updateEndOfFiveMinutes();
	void updateEndOfHour();
	void updateEndOfDay();
	void updateEndOfWeek(bool gameStart);
	void updateUfoGrowth();
	void updateItemMarket();
	void updateOrgFinances();
	void weeklyPlayerUpdate();
	int calculateFundingModifier() const;

	void logEvent(GameEvent *ev);

	// Following members are not serialized
	bool newGame = false;
	bool skipTurboCalculations = false;

	// Loads all mods set in the options - note this likely requires the mod data directories to
	// already be added to the filesystem
	void loadMods();
	// appends a GameState package from "submodPath", relative to the currently set data directories
	// Returns true on success, false on failure
	bool appendGameState(const UString &gamestatePath);
};

}; // namespace OpenApoc
