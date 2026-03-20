// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Centralized AI gameplay tag declarations for the UWAI module.
 *
 * All AI-related tags are declared here as extern FNativeGameplayTag and defined
 * in UWAITags.cpp using UE_DEFINE_GAMEPLAY_TAG. This replaces scattered
 * FGameplayTag::RequestGameplayTag() calls with compile-time-safe references.
 *
 * Usage: #include "AI/UWAITags.h" then use UWTags::AI_Spectrum_Stability etc.
 */
namespace UWTags
{
	// ===== Personality Spectra (9) =====
	// Continuous 0.0–1.0 floats on UUWPersonalityComponent.
	// Three super-axes: Temperament (feel), Agency (act), Sociality (relate).

	// Temperament
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Stability;       // Emotional Stability
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Optimism;        // Outlook
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Sensitivity;     // Perceptual Sensitivity

	// Agency
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Assertiveness;   // Social Dominance
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Discipline;      // Self-regulation
	extern UWAI_API FNativeGameplayTag AI_Spectrum_RiskTolerance;   // Risk Appetite

	// Sociality
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Warmth;          // Emotional Warmth
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Trust;           // Default Trust
	extern UWAI_API FNativeGameplayTag AI_Spectrum_Morality;        // Ethical Compass

	// ===== Personality Facets (27) — 3 per spectrum =====
	// Effective value = parent spectrum ± facet offset, clamped 0–1.

	// Stability facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Composure;
	extern UWAI_API FNativeGameplayTag AI_Facet_Resilience;
	extern UWAI_API FNativeGameplayTag AI_Facet_Patience;

	// Optimism facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Hopefulness;
	extern UWAI_API FNativeGameplayTag AI_Facet_Humor;
	extern UWAI_API FNativeGameplayTag AI_Facet_Gratitude;

	// Sensitivity facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Empathy;
	extern UWAI_API FNativeGameplayTag AI_Facet_Aesthetic;
	extern UWAI_API FNativeGameplayTag AI_Facet_PainThreshold;

	// Assertiveness facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Dominance;
	extern UWAI_API FNativeGameplayTag AI_Facet_Initiative;
	extern UWAI_API FNativeGameplayTag AI_Facet_Persuasion;

	// Discipline facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Planning;
	extern UWAI_API FNativeGameplayTag AI_Facet_Persistence;
	extern UWAI_API FNativeGameplayTag AI_Facet_Orderliness;

	// RiskTolerance facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Adventurousness;
	extern UWAI_API FNativeGameplayTag AI_Facet_Gambling;
	extern UWAI_API FNativeGameplayTag AI_Facet_Innovation;

	// Warmth facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Affection;
	extern UWAI_API FNativeGameplayTag AI_Facet_Generosity;
	extern UWAI_API FNativeGameplayTag AI_Facet_Forgiveness;

	// Trust facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Openness;
	extern UWAI_API FNativeGameplayTag AI_Facet_Loyalty;
	extern UWAI_API FNativeGameplayTag AI_Facet_Vulnerability;

	// Morality facets
	extern UWAI_API FNativeGameplayTag AI_Facet_Justice;
	extern UWAI_API FNativeGameplayTag AI_Facet_Honesty;
	extern UWAI_API FNativeGameplayTag AI_Facet_Compassion;

	// ===== Psychological Needs (Axis 5 extension) =====
	extern UWAI_API FNativeGameplayTag Need_Psychological_Validation;
	extern UWAI_API FNativeGameplayTag Need_Psychological_Autonomy;
	extern UWAI_API FNativeGameplayTag Need_Psychological_Competence;
	extern UWAI_API FNativeGameplayTag Need_Psychological_Connection;
	extern UWAI_API FNativeGameplayTag Need_Psychological_Meaning;

	// ===== Social Opinion Axes =====
	extern UWAI_API FNativeGameplayTag Social_Opinion_Trust;
	extern UWAI_API FNativeGameplayTag Social_Opinion_Respect;
	extern UWAI_API FNativeGameplayTag Social_Opinion_Fear;
	extern UWAI_API FNativeGameplayTag Social_Opinion_Affection;
	extern UWAI_API FNativeGameplayTag Social_Opinion_Rivalry;

	// ===== AI Memory Tags (replace hardcoded strings) =====
	extern UWAI_API FNativeGameplayTag AI_Memory_InvestigatePoint;
	extern UWAI_API FNativeGameplayTag AI_Memory_Attacker;
	extern UWAI_API FNativeGameplayTag AI_Memory_GiftReceived;
	extern UWAI_API FNativeGameplayTag AI_Memory_CombatAlly;
	extern UWAI_API FNativeGameplayTag AI_Memory_Betrayal;

	// ===== AI Stimulus Tags (replace hardcoded strings) =====
	extern UWAI_API FNativeGameplayTag AI_Stimulus_Damage;
	extern UWAI_API FNativeGameplayTag AI_Stimulus_Sound;
	extern UWAI_API FNativeGameplayTag AI_Stimulus_Visual;
	extern UWAI_API FNativeGameplayTag AI_Stimulus_Social;

	// ===== Emotion Tags (Plutchik-based) =====
	extern UWAI_API FNativeGameplayTag AI_Emotion_Fear;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Anger;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Joy;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Sadness;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Surprise;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Disgust;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Trust;
	extern UWAI_API FNativeGameplayTag AI_Emotion_Anticipation;

	// ===== Influence Map Layer Tags =====
	extern UWAI_API FNativeGameplayTag AI_Influence_Threat;
	extern UWAI_API FNativeGameplayTag AI_Influence_Cover;
	extern UWAI_API FNativeGameplayTag AI_Influence_Territory;
	extern UWAI_API FNativeGameplayTag AI_Influence_Ally;
}
