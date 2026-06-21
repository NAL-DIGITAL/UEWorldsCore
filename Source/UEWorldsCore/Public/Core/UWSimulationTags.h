// Copyright NALWorlds Team. All Rights Reserved.
//
// Tag declarations for the universal simulation layer.
// See docs/architecture/universal-simulation-architecture.md
//
// These extend the same UWTags namespace as UWGameplayTags.h to keep
// tag discovery uniform across modules.

#pragma once

#include "NativeGameplayTags.h"

namespace UWTags
{
    // =========================================================================
    // UW.Material.* — material identity and state
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Material_State_Solid;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_State_Liquid;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_State_Gas;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_State_Plasma;

    extern UEWORLDSCORE_API FNativeGameplayTag Material_Metal_Steel;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Metal_Iron;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Metal_Copper;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Metal_Aluminum;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Metal_Gold;

    extern UEWORLDSCORE_API FNativeGameplayTag Material_Liquid_Water;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Liquid_Oil;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Liquid_Lava;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Liquid_Blood;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Liquid_Acid;

    extern UEWORLDSCORE_API FNativeGameplayTag Material_Organic_Wood;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Organic_Flesh;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Organic_Cloth;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Organic_Leather;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Organic_Paper;

    extern UEWORLDSCORE_API FNativeGameplayTag Material_Mineral_Stone;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Mineral_Glass;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Mineral_Concrete;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Mineral_Sand;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Mineral_Salt;

    extern UEWORLDSCORE_API FNativeGameplayTag Material_Effect_Fire;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Effect_Smoke;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Effect_Steam;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Effect_Ice;
    extern UEWORLDSCORE_API FNativeGameplayTag Material_Effect_Ash;

    // =========================================================================
    // UW.Process.* — time-based processes
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Rot;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Rust;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Grow;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Heal;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Ferment;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Erode;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Crystallize;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Decay;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Cure;
    extern UEWORLDSCORE_API FNativeGameplayTag Process_Dry;

    // =========================================================================
    // UW.Contagion.* — propagating payloads
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Disease;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Disease_Influenza;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Disease_Plague;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Disease_Cold;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Rumor;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Fire;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Culture;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Technology;
    extern UEWORLDSCORE_API FNativeGameplayTag Contagion_Emotion;

    // =========================================================================
    // UW.Reaction.* — reaction outcomes
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Extinguish;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Combust;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Dissolve;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Freeze;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Melt;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Vaporize;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Condense;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Sublimate;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Electrify;
    extern UEWORLDSCORE_API FNativeGameplayTag Reaction_Corrode;

    // =========================================================================
    // UW.Event.* — gameplay messages broadcast on the bus
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Event_Damage;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_Death;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_GiftGiven;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_RuleBroken;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_PhaseTransition;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_PhaseTransition_Melt;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_PhaseTransition_Freeze;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_PhaseTransition_Ignite;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_PhaseTransition_Vaporize;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_ItemTaken;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_NPCMet;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_CrimeCommitted;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_KindActPerformed;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_Contact;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_NeedCritical;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_ConditionApplied;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_ReactionFired;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_TraitAdded;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_DialogueSpoken;

    // UW.Event.History.* — pre-play backstory events recorded by UUWHistorySubsystem
    extern UEWORLDSCORE_API FNativeGameplayTag Event_History_War;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_History_Plague;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_History_Hero;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_History_Famine;
    extern UEWORLDSCORE_API FNativeGameplayTag Event_History_Migration;

    // =========================================================================
    // UW.Need.* — biological/psychological needs (PZ Moodles + extensions)
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Hunger;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Thirst;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Fatigue;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Pain;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_BodyTemperature;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Bleeding;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Stress;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Boredom;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Cold;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Drunk;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Endurance;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_HeavyLoad;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Overheating;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Hypothermia;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Hungover;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Injured;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Panicked;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Sick;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Tired;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Unhappiness;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Wetness;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_SleepDeprivation;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_OxygenLow;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Loneliness;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Social;

    // Severity stages
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Stage_Mild;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Stage_Moderate;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Stage_Severe;
    extern UEWORLDSCORE_API FNativeGameplayTag Need_Stage_Critical;

    // =========================================================================
    // UW.Condition.* — RimWorld Hediff-style persistent effects
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Wound;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Wound_Cut;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Wound_Bruise;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Wound_Burn;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Wound_Frostbite;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Wound_BrokenBone;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Infection;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Disease;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Disease_Flu;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Disease_FoodPoisoning;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Addiction;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Addiction_Alcohol;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Addiction_Stimulant;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Implant;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Buff;
    extern UEWORLDSCORE_API FNativeGameplayTag Condition_Debuff;

    // =========================================================================
    // UW.Trait.* — permanent character properties (mutations, lineage, perks)
    // Sprint 1 C5+C6: these are NOT Hediffs. Use UUWTraitComponent.
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Trait;
    extern UEWORLDSCORE_API FNativeGameplayTag Trait_Mutation;
    extern UEWORLDSCORE_API FNativeGameplayTag Trait_Lineage;
    extern UEWORLDSCORE_API FNativeGameplayTag Trait_Perk;
    extern UEWORLDSCORE_API FNativeGameplayTag Trait_Background;
    extern UEWORLDSCORE_API FNativeGameplayTag Trait_Mutation_Bird;
    extern UEWORLDSCORE_API FNativeGameplayTag Trait_Mutation_Feline;

    // =========================================================================
    // UW.Body.* — body parts for limb-specific damage / conditions
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Head;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Neck;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Torso;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_ArmLeft;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_ArmRight;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_HandLeft;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_HandRight;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_LegLeft;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_LegRight;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_FootLeft;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_FootRight;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Eye;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Heart;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Lung;
    extern UEWORLDSCORE_API FNativeGameplayTag Body_Brain;

    // =========================================================================
    // UW.Faction.* — faction identities for reputation web
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Player;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Bandit;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Wildlife;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Civilian;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Guard;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Merchant;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Cultist;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Hostile;
    extern UEWORLDSCORE_API FNativeGameplayTag Faction_Neutral;

    // =========================================================================
    // UW.Personality.* — Big Five OCEAN traits
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Personality_Openness;
    extern UEWORLDSCORE_API FNativeGameplayTag Personality_Conscientiousness;
    extern UEWORLDSCORE_API FNativeGameplayTag Personality_Extraversion;
    extern UEWORLDSCORE_API FNativeGameplayTag Personality_Agreeableness;
    extern UEWORLDSCORE_API FNativeGameplayTag Personality_Neuroticism;

    // =========================================================================
    // UW.Emotion.* — Plutchik 8 primary + 14 OCC derived
    // =========================================================================
    // Plutchik primary
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Joy;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Sadness;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Anger;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Fear;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Trust;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Disgust;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Surprise;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Anticipation;

    // OCC derived (Ortony/Clore/Collins)
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Hope;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Distress;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Relief;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Disappointment;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Pride;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Shame;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Admiration;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Reproach;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Gratitude;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Pity;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Resentment;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Gloating;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Envy;
    extern UEWORLDSCORE_API FNativeGameplayTag Emotion_Love;

    // =========================================================================
    // UW.Goal.* — appraisal goal categories (Maslow-inspired)
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Survive;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Safety;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Belonging;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Esteem;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Wealth;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Knowledge;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_SelfActualize;
    extern UEWORLDSCORE_API FNativeGameplayTag Goal_Protect_Family;

    // =========================================================================
    // UW.Goods.* — economic goods categories (Vic3-style)
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Food;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Water;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Clothing;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Shelter;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Tools;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Luxury;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Entertainment;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Services;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Fuel;
    extern UEWORLDSCORE_API FNativeGameplayTag Goods_Medicine;

    // =========================================================================
    // UW.Strata.* — economic/social strata
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Strata_Peasant;
    extern UEWORLDSCORE_API FNativeGameplayTag Strata_Worker;
    extern UEWORLDSCORE_API FNativeGameplayTag Strata_MiddleClass;
    extern UEWORLDSCORE_API FNativeGameplayTag Strata_Capitalist;
    extern UEWORLDSCORE_API FNativeGameplayTag Strata_Aristocrat;

    // =========================================================================
    // UW.Species.* — ecological species
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Species_Human;
    extern UEWORLDSCORE_API FNativeGameplayTag Species_Wolf;
    extern UEWORLDSCORE_API FNativeGameplayTag Species_Deer;
    extern UEWORLDSCORE_API FNativeGameplayTag Species_Rabbit;
    extern UEWORLDSCORE_API FNativeGameplayTag Species_Boar;
    extern UEWORLDSCORE_API FNativeGameplayTag Species_Bear;

    // =========================================================================
    // UW.Biome.* — ecological habitats (Lotka-Volterra carrying capacity)
    // =========================================================================
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Forest;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Desert;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Tundra;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Grassland;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Swamp;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Ocean;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Mountain;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Cave;
    extern UEWORLDSCORE_API FNativeGameplayTag Biome_Urban;
}
