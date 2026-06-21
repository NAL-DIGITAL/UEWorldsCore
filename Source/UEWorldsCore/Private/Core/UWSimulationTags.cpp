// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSimulationTags.h"

namespace UWTags
{
    // ---- UW.Material.State.* ----
    UE_DEFINE_GAMEPLAY_TAG(Material_State_Solid,  "UW.Material.State.Solid");
    UE_DEFINE_GAMEPLAY_TAG(Material_State_Liquid, "UW.Material.State.Liquid");
    UE_DEFINE_GAMEPLAY_TAG(Material_State_Gas,    "UW.Material.State.Gas");
    UE_DEFINE_GAMEPLAY_TAG(Material_State_Plasma, "UW.Material.State.Plasma");

    UE_DEFINE_GAMEPLAY_TAG(Material_Metal_Steel,    "UW.Material.Metal.Steel");
    UE_DEFINE_GAMEPLAY_TAG(Material_Metal_Iron,     "UW.Material.Metal.Iron");
    UE_DEFINE_GAMEPLAY_TAG(Material_Metal_Copper,   "UW.Material.Metal.Copper");
    UE_DEFINE_GAMEPLAY_TAG(Material_Metal_Aluminum, "UW.Material.Metal.Aluminum");
    UE_DEFINE_GAMEPLAY_TAG(Material_Metal_Gold,     "UW.Material.Metal.Gold");

    UE_DEFINE_GAMEPLAY_TAG(Material_Liquid_Water, "UW.Material.Liquid.Water");
    UE_DEFINE_GAMEPLAY_TAG(Material_Liquid_Oil,   "UW.Material.Liquid.Oil");
    UE_DEFINE_GAMEPLAY_TAG(Material_Liquid_Lava,  "UW.Material.Liquid.Lava");
    UE_DEFINE_GAMEPLAY_TAG(Material_Liquid_Blood, "UW.Material.Liquid.Blood");
    UE_DEFINE_GAMEPLAY_TAG(Material_Liquid_Acid,  "UW.Material.Liquid.Acid");

    UE_DEFINE_GAMEPLAY_TAG(Material_Organic_Wood,    "UW.Material.Organic.Wood");
    UE_DEFINE_GAMEPLAY_TAG(Material_Organic_Flesh,   "UW.Material.Organic.Flesh");
    UE_DEFINE_GAMEPLAY_TAG(Material_Organic_Cloth,   "UW.Material.Organic.Cloth");
    UE_DEFINE_GAMEPLAY_TAG(Material_Organic_Leather, "UW.Material.Organic.Leather");
    UE_DEFINE_GAMEPLAY_TAG(Material_Organic_Paper,   "UW.Material.Organic.Paper");

    UE_DEFINE_GAMEPLAY_TAG(Material_Mineral_Stone,    "UW.Material.Mineral.Stone");
    UE_DEFINE_GAMEPLAY_TAG(Material_Mineral_Glass,    "UW.Material.Mineral.Glass");
    UE_DEFINE_GAMEPLAY_TAG(Material_Mineral_Concrete, "UW.Material.Mineral.Concrete");
    UE_DEFINE_GAMEPLAY_TAG(Material_Mineral_Sand,     "UW.Material.Mineral.Sand");
    UE_DEFINE_GAMEPLAY_TAG(Material_Mineral_Salt,     "UW.Material.Mineral.Salt");

    UE_DEFINE_GAMEPLAY_TAG(Material_Effect_Fire,  "UW.Material.Effect.Fire");
    UE_DEFINE_GAMEPLAY_TAG(Material_Effect_Smoke, "UW.Material.Effect.Smoke");
    UE_DEFINE_GAMEPLAY_TAG(Material_Effect_Steam, "UW.Material.Effect.Steam");
    UE_DEFINE_GAMEPLAY_TAG(Material_Effect_Ice,   "UW.Material.Effect.Ice");
    UE_DEFINE_GAMEPLAY_TAG(Material_Effect_Ash,   "UW.Material.Effect.Ash");

    // ---- UW.Process.* ----
    UE_DEFINE_GAMEPLAY_TAG(Process_Rot,         "UW.Process.Rot");
    UE_DEFINE_GAMEPLAY_TAG(Process_Rust,        "UW.Process.Rust");
    UE_DEFINE_GAMEPLAY_TAG(Process_Grow,        "UW.Process.Grow");
    UE_DEFINE_GAMEPLAY_TAG(Process_Heal,        "UW.Process.Heal");
    UE_DEFINE_GAMEPLAY_TAG(Process_Ferment,     "UW.Process.Ferment");
    UE_DEFINE_GAMEPLAY_TAG(Process_Erode,       "UW.Process.Erode");
    UE_DEFINE_GAMEPLAY_TAG(Process_Crystallize, "UW.Process.Crystallize");
    UE_DEFINE_GAMEPLAY_TAG(Process_Decay,       "UW.Process.Decay");
    UE_DEFINE_GAMEPLAY_TAG(Process_Cure,        "UW.Process.Cure");
    UE_DEFINE_GAMEPLAY_TAG(Process_Dry,         "UW.Process.Dry");

    // ---- UW.Contagion.* ----
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Disease,           "UW.Contagion.Disease");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Disease_Influenza, "UW.Contagion.Disease.Influenza");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Disease_Plague,    "UW.Contagion.Disease.Plague");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Disease_Cold,      "UW.Contagion.Disease.Cold");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Rumor,      "UW.Contagion.Rumor");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Fire,       "UW.Contagion.Fire");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Culture,    "UW.Contagion.Culture");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Technology, "UW.Contagion.Technology");
    UE_DEFINE_GAMEPLAY_TAG(Contagion_Emotion,    "UW.Contagion.Emotion");

    // ---- UW.Reaction.* ----
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Extinguish, "UW.Reaction.Extinguish");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Combust,    "UW.Reaction.Combust");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Dissolve,   "UW.Reaction.Dissolve");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Freeze,     "UW.Reaction.Freeze");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Melt,       "UW.Reaction.Melt");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Vaporize,   "UW.Reaction.Vaporize");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Condense,   "UW.Reaction.Condense");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Sublimate,  "UW.Reaction.Sublimate");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Electrify,  "UW.Reaction.Electrify");
    UE_DEFINE_GAMEPLAY_TAG(Reaction_Corrode,    "UW.Reaction.Corrode");

    // ---- UW.Event.* ----
    UE_DEFINE_GAMEPLAY_TAG(Event_Damage,                   "UW.Event.Damage");
    UE_DEFINE_GAMEPLAY_TAG(Event_Death,                    "UW.Event.Death");
    UE_DEFINE_GAMEPLAY_TAG(Event_GiftGiven,                "UW.Event.GiftGiven");
    UE_DEFINE_GAMEPLAY_TAG(Event_RuleBroken,               "UW.Event.RuleBroken");
    UE_DEFINE_GAMEPLAY_TAG(Event_PhaseTransition,          "UW.Event.PhaseTransition");
    UE_DEFINE_GAMEPLAY_TAG(Event_PhaseTransition_Melt,     "UW.Event.PhaseTransition.Melt");
    UE_DEFINE_GAMEPLAY_TAG(Event_PhaseTransition_Freeze,   "UW.Event.PhaseTransition.Freeze");
    UE_DEFINE_GAMEPLAY_TAG(Event_PhaseTransition_Ignite,   "UW.Event.PhaseTransition.Ignite");
    UE_DEFINE_GAMEPLAY_TAG(Event_PhaseTransition_Vaporize, "UW.Event.PhaseTransition.Vaporize");
    UE_DEFINE_GAMEPLAY_TAG(Event_ItemTaken,                "UW.Event.ItemTaken");
    UE_DEFINE_GAMEPLAY_TAG(Event_NPCMet,                   "UW.Event.NPCMet");
    UE_DEFINE_GAMEPLAY_TAG(Event_CrimeCommitted,           "UW.Event.CrimeCommitted");
    UE_DEFINE_GAMEPLAY_TAG(Event_KindActPerformed,         "UW.Event.KindActPerformed");
    UE_DEFINE_GAMEPLAY_TAG(Event_Contact,                  "UW.Event.Contact");
    UE_DEFINE_GAMEPLAY_TAG(Event_NeedCritical,             "UW.Event.NeedCritical");
    UE_DEFINE_GAMEPLAY_TAG(Event_ConditionApplied,         "UW.Event.ConditionApplied");
    UE_DEFINE_GAMEPLAY_TAG(Event_ReactionFired,            "UW.Event.ReactionFired");
    UE_DEFINE_GAMEPLAY_TAG(Event_TraitAdded,               "UW.Event.TraitAdded");
    UE_DEFINE_GAMEPLAY_TAG(Event_DialogueSpoken,           "UW.Event.DialogueSpoken");

    // UW.Event.History.* — backstory events from UUWHistorySubsystem (Sprint 3, 2026-06-02)
    UE_DEFINE_GAMEPLAY_TAG(Event_History_War,              "UW.Event.History.War");
    UE_DEFINE_GAMEPLAY_TAG(Event_History_Plague,           "UW.Event.History.Plague");
    UE_DEFINE_GAMEPLAY_TAG(Event_History_Hero,             "UW.Event.History.Hero");
    UE_DEFINE_GAMEPLAY_TAG(Event_History_Famine,           "UW.Event.History.Famine");
    UE_DEFINE_GAMEPLAY_TAG(Event_History_Migration,        "UW.Event.History.Migration");

    // ---- UW.Need.* ----
    UE_DEFINE_GAMEPLAY_TAG(Need_Hunger,           "UW.Need.Hunger");
    UE_DEFINE_GAMEPLAY_TAG(Need_Thirst,           "UW.Need.Thirst");
    UE_DEFINE_GAMEPLAY_TAG(Need_Fatigue,          "UW.Need.Fatigue");
    UE_DEFINE_GAMEPLAY_TAG(Need_Pain,             "UW.Need.Pain");
    UE_DEFINE_GAMEPLAY_TAG(Need_BodyTemperature,  "UW.Need.BodyTemperature");
    UE_DEFINE_GAMEPLAY_TAG(Need_Bleeding,         "UW.Need.Bleeding");
    UE_DEFINE_GAMEPLAY_TAG(Need_Stress,           "UW.Need.Stress");
    UE_DEFINE_GAMEPLAY_TAG(Need_Boredom,          "UW.Need.Boredom");
    UE_DEFINE_GAMEPLAY_TAG(Need_Cold,             "UW.Need.Cold");
    UE_DEFINE_GAMEPLAY_TAG(Need_Drunk,            "UW.Need.Drunk");
    UE_DEFINE_GAMEPLAY_TAG(Need_Endurance,        "UW.Need.Endurance");
    UE_DEFINE_GAMEPLAY_TAG(Need_HeavyLoad,        "UW.Need.HeavyLoad");
    UE_DEFINE_GAMEPLAY_TAG(Need_Overheating,      "UW.Need.Overheating");
    UE_DEFINE_GAMEPLAY_TAG(Need_Hypothermia,      "UW.Need.Hypothermia");
    UE_DEFINE_GAMEPLAY_TAG(Need_Hungover,         "UW.Need.Hungover");
    UE_DEFINE_GAMEPLAY_TAG(Need_Injured,          "UW.Need.Injured");
    UE_DEFINE_GAMEPLAY_TAG(Need_Panicked,         "UW.Need.Panicked");
    UE_DEFINE_GAMEPLAY_TAG(Need_Sick,             "UW.Need.Sick");
    UE_DEFINE_GAMEPLAY_TAG(Need_Tired,            "UW.Need.Tired");
    UE_DEFINE_GAMEPLAY_TAG(Need_Unhappiness,      "UW.Need.Unhappiness");
    UE_DEFINE_GAMEPLAY_TAG(Need_Wetness,          "UW.Need.Wetness");
    UE_DEFINE_GAMEPLAY_TAG(Need_SleepDeprivation, "UW.Need.SleepDeprivation");
    UE_DEFINE_GAMEPLAY_TAG(Need_OxygenLow,        "UW.Need.OxygenLow");
    UE_DEFINE_GAMEPLAY_TAG(Need_Loneliness,       "UW.Need.Loneliness");
    UE_DEFINE_GAMEPLAY_TAG(Need_Social,           "UW.Need.Social");

    UE_DEFINE_GAMEPLAY_TAG(Need_Stage_Mild,     "UW.Need.Stage.Mild");
    UE_DEFINE_GAMEPLAY_TAG(Need_Stage_Moderate, "UW.Need.Stage.Moderate");
    UE_DEFINE_GAMEPLAY_TAG(Need_Stage_Severe,   "UW.Need.Stage.Severe");
    UE_DEFINE_GAMEPLAY_TAG(Need_Stage_Critical, "UW.Need.Stage.Critical");

    // ---- UW.Condition.* ----
    UE_DEFINE_GAMEPLAY_TAG(Condition_Wound,                  "UW.Condition.Wound");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Wound_Cut,              "UW.Condition.Wound.Cut");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Wound_Bruise,           "UW.Condition.Wound.Bruise");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Wound_Burn,             "UW.Condition.Wound.Burn");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Wound_Frostbite,        "UW.Condition.Wound.Frostbite");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Wound_BrokenBone,       "UW.Condition.Wound.BrokenBone");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Infection,              "UW.Condition.Infection");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Disease,                "UW.Condition.Disease");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Disease_Flu,            "UW.Condition.Disease.Flu");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Disease_FoodPoisoning,  "UW.Condition.Disease.FoodPoisoning");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Addiction,              "UW.Condition.Addiction");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Addiction_Alcohol,      "UW.Condition.Addiction.Alcohol");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Addiction_Stimulant,    "UW.Condition.Addiction.Stimulant");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Implant,                "UW.Condition.Implant");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Buff,                   "UW.Condition.Buff");
    UE_DEFINE_GAMEPLAY_TAG(Condition_Debuff,                 "UW.Condition.Debuff");

    // ---- UW.Trait.* (Sprint 1 C5+C6) ----
    UE_DEFINE_GAMEPLAY_TAG(Trait,                  "UW.Trait");
    UE_DEFINE_GAMEPLAY_TAG(Trait_Mutation,         "UW.Trait.Mutation");
    UE_DEFINE_GAMEPLAY_TAG(Trait_Lineage,          "UW.Trait.Lineage");
    UE_DEFINE_GAMEPLAY_TAG(Trait_Perk,             "UW.Trait.Perk");
    UE_DEFINE_GAMEPLAY_TAG(Trait_Background,       "UW.Trait.Background");
    UE_DEFINE_GAMEPLAY_TAG(Trait_Mutation_Bird,    "UW.Trait.Mutation.Bird");
    UE_DEFINE_GAMEPLAY_TAG(Trait_Mutation_Feline,  "UW.Trait.Mutation.Feline");

    // ---- UW.Body.* ----
    UE_DEFINE_GAMEPLAY_TAG(Body_Head,      "UW.Body.Head");
    UE_DEFINE_GAMEPLAY_TAG(Body_Neck,      "UW.Body.Neck");
    UE_DEFINE_GAMEPLAY_TAG(Body_Torso,     "UW.Body.Torso");
    UE_DEFINE_GAMEPLAY_TAG(Body_ArmLeft,   "UW.Body.ArmLeft");
    UE_DEFINE_GAMEPLAY_TAG(Body_ArmRight,  "UW.Body.ArmRight");
    UE_DEFINE_GAMEPLAY_TAG(Body_HandLeft,  "UW.Body.HandLeft");
    UE_DEFINE_GAMEPLAY_TAG(Body_HandRight, "UW.Body.HandRight");
    UE_DEFINE_GAMEPLAY_TAG(Body_LegLeft,   "UW.Body.LegLeft");
    UE_DEFINE_GAMEPLAY_TAG(Body_LegRight,  "UW.Body.LegRight");
    UE_DEFINE_GAMEPLAY_TAG(Body_FootLeft,  "UW.Body.FootLeft");
    UE_DEFINE_GAMEPLAY_TAG(Body_FootRight, "UW.Body.FootRight");
    UE_DEFINE_GAMEPLAY_TAG(Body_Eye,       "UW.Body.Eye");
    UE_DEFINE_GAMEPLAY_TAG(Body_Heart,     "UW.Body.Heart");
    UE_DEFINE_GAMEPLAY_TAG(Body_Lung,      "UW.Body.Lung");
    UE_DEFINE_GAMEPLAY_TAG(Body_Brain,     "UW.Body.Brain");

    // ---- UW.Faction.* ----
    UE_DEFINE_GAMEPLAY_TAG(Faction_Player,   "UW.Faction.Player");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Bandit,   "UW.Faction.Bandit");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Wildlife, "UW.Faction.Wildlife");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Civilian, "UW.Faction.Civilian");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Guard,    "UW.Faction.Guard");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Merchant, "UW.Faction.Merchant");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Cultist,  "UW.Faction.Cultist");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Hostile,  "UW.Faction.Hostile");
    UE_DEFINE_GAMEPLAY_TAG(Faction_Neutral,  "UW.Faction.Neutral");

    // ---- UW.Personality.* ----
    UE_DEFINE_GAMEPLAY_TAG(Personality_Openness,          "UW.Personality.Openness");
    UE_DEFINE_GAMEPLAY_TAG(Personality_Conscientiousness, "UW.Personality.Conscientiousness");
    UE_DEFINE_GAMEPLAY_TAG(Personality_Extraversion,      "UW.Personality.Extraversion");
    UE_DEFINE_GAMEPLAY_TAG(Personality_Agreeableness,     "UW.Personality.Agreeableness");
    UE_DEFINE_GAMEPLAY_TAG(Personality_Neuroticism,       "UW.Personality.Neuroticism");

    // ---- UW.Emotion.* (Plutchik primary) ----
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Joy,          "UW.Emotion.Joy");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Sadness,      "UW.Emotion.Sadness");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Anger,        "UW.Emotion.Anger");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Fear,         "UW.Emotion.Fear");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Trust,        "UW.Emotion.Trust");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Disgust,      "UW.Emotion.Disgust");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Surprise,     "UW.Emotion.Surprise");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Anticipation, "UW.Emotion.Anticipation");

    // ---- UW.Emotion.* (OCC derived) ----
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Hope,           "UW.Emotion.Hope");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Distress,       "UW.Emotion.Distress");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Relief,         "UW.Emotion.Relief");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Disappointment, "UW.Emotion.Disappointment");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Pride,          "UW.Emotion.Pride");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Shame,          "UW.Emotion.Shame");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Admiration,     "UW.Emotion.Admiration");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Reproach,       "UW.Emotion.Reproach");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Gratitude,      "UW.Emotion.Gratitude");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Pity,           "UW.Emotion.Pity");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Resentment,     "UW.Emotion.Resentment");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Gloating,       "UW.Emotion.Gloating");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Envy,           "UW.Emotion.Envy");
    UE_DEFINE_GAMEPLAY_TAG(Emotion_Love,           "UW.Emotion.Love");

    // ---- UW.Goal.* ----
    UE_DEFINE_GAMEPLAY_TAG(Goal_Survive,        "UW.Goal.Survive");
    UE_DEFINE_GAMEPLAY_TAG(Goal_Safety,         "UW.Goal.Safety");
    UE_DEFINE_GAMEPLAY_TAG(Goal_Belonging,      "UW.Goal.Belonging");
    UE_DEFINE_GAMEPLAY_TAG(Goal_Esteem,         "UW.Goal.Esteem");
    UE_DEFINE_GAMEPLAY_TAG(Goal_Wealth,         "UW.Goal.Wealth");
    UE_DEFINE_GAMEPLAY_TAG(Goal_Knowledge,      "UW.Goal.Knowledge");
    UE_DEFINE_GAMEPLAY_TAG(Goal_SelfActualize,  "UW.Goal.SelfActualize");
    UE_DEFINE_GAMEPLAY_TAG(Goal_Protect_Family, "UW.Goal.Protect.Family");

    // ---- UW.Goods.* ----
    UE_DEFINE_GAMEPLAY_TAG(Goods_Food,          "UW.Goods.Food");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Water,         "UW.Goods.Water");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Clothing,      "UW.Goods.Clothing");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Shelter,       "UW.Goods.Shelter");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Tools,         "UW.Goods.Tools");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Luxury,        "UW.Goods.Luxury");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Entertainment, "UW.Goods.Entertainment");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Services,      "UW.Goods.Services");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Fuel,          "UW.Goods.Fuel");
    UE_DEFINE_GAMEPLAY_TAG(Goods_Medicine,      "UW.Goods.Medicine");

    // ---- UW.Strata.* ----
    UE_DEFINE_GAMEPLAY_TAG(Strata_Peasant,     "UW.Strata.Peasant");
    UE_DEFINE_GAMEPLAY_TAG(Strata_Worker,      "UW.Strata.Worker");
    UE_DEFINE_GAMEPLAY_TAG(Strata_MiddleClass, "UW.Strata.MiddleClass");
    UE_DEFINE_GAMEPLAY_TAG(Strata_Capitalist,  "UW.Strata.Capitalist");
    UE_DEFINE_GAMEPLAY_TAG(Strata_Aristocrat,  "UW.Strata.Aristocrat");

    // ---- UW.Species.* ----
    UE_DEFINE_GAMEPLAY_TAG(Species_Human,  "UW.Species.Human");
    UE_DEFINE_GAMEPLAY_TAG(Species_Wolf,   "UW.Species.Wolf");
    UE_DEFINE_GAMEPLAY_TAG(Species_Deer,   "UW.Species.Deer");
    UE_DEFINE_GAMEPLAY_TAG(Species_Rabbit, "UW.Species.Rabbit");
    UE_DEFINE_GAMEPLAY_TAG(Species_Boar,   "UW.Species.Boar");
    UE_DEFINE_GAMEPLAY_TAG(Species_Bear,   "UW.Species.Bear");

    // ---- UW.Biome.* ----
    UE_DEFINE_GAMEPLAY_TAG(Biome_Forest,    "UW.Biome.Forest");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Desert,    "UW.Biome.Desert");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Tundra,    "UW.Biome.Tundra");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Grassland, "UW.Biome.Grassland");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Swamp,     "UW.Biome.Swamp");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Ocean,     "UW.Biome.Ocean");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Mountain,  "UW.Biome.Mountain");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Cave,      "UW.Biome.Cave");
    UE_DEFINE_GAMEPLAY_TAG(Biome_Urban,     "UW.Biome.Urban");
}
