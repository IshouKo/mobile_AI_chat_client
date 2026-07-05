/**
 * Speaker Configuration
 *
 * Hardcoded per-speaker median_prob values for the PED (pitch/energy/duration) model.
 * Extracted from median_prob.bin files.
 */

export interface SpeakerConfig {
  sid: number;               // Speaker ID for the encoder (528-speaker model)
  pitchProb: Float32Array;   // 18 values
  energyProb: Float32Array;  // 7 values
  durProb: Float32Array;     // 13 values
  tempo: number;             // Length scale multiplier
}

export const SPEAKERS: Record<string, SpeakerConfig> = {
  itaman: {
    sid: 237,  // kindle_読書の技法 (male, mean_pitch=131 Hz)
    pitchProb: new Float32Array([
      0.0, 0.0, 0.13466599583625793, 0.35029956698417664, 0.27123579382896423,
      0.1644548922777176, 0.06640909612178802, 0.010638893581926823,
      0.0011758777545765042, 0.0004479534109123051, 0.00011198835272807628,
      0.0005039476091042161, 0.0, 0.0, 5.599417636403814e-05, 0.0, 0.0, 0.0,
    ]),
    energyProb: new Float32Array([
      0.39851054549217224, 0.24424660205841064, 0.1706702560186386,
      0.09681393206119537, 0.055154263973236084, 0.032924577593803406,
      0.0016798252472653985,
    ]),
    durProb: new Float32Array([
      0.592138409614563, 0.330981582403183, 0.024749426171183586,
      0.017358195036649704, 0.0193179901689291, 0.005823394283652306,
      0.003527633147314191, 0.0018478077836334705, 0.002631726209074259,
      0.0007839184836484492, 0.0006159359472803771, 0.00011198835272807628,
      0.00011198835272807628,
    ]),
    tempo: 1.0,
  },
  kiriyama: {
    sid: 240,  // kiriyama (female, mean_pitch=246 Hz)
    pitchProb: new Float32Array([
      0.0, 0.0, 0.0, 0.0, 0.0, 0.04511278122663498, 0.1654135286808014,
      0.2255639135837555, 0.13533835113048553, 0.11278195679187775,
      0.18796992301940918, 0.10526315867900848, 0.0, 0.0,
      0.02255639061331749, 0.0, 0.0, 0.0,
    ]),
    energyProb: new Float32Array([
      0.011904762126505375, 0.1428571492433548, 0.190476194024086,
      0.261904776096344, 0.130952388048172, 0.1785714328289032,
      0.0833333358168602,
    ]),
    durProb: new Float32Array([
      0.4404761791229248, 0.511904776096344, 0.0, 0.011904762126505375,
      0.011904762126505375, 0.011904762126505375, 0.0, 0.0, 0.0,
      0.011904762126505375, 0.0, 0.0, 0.0,
    ]),
    tempo: 1.2,
  },
};

/**
 * Get speaker config by name. Defaults to itaman.
 */
export function getSpeakerConfig(name: string): SpeakerConfig {
  return SPEAKERS[name] ?? SPEAKERS.itaman;
}

/**
 * Map avatar gender to speaker name.
 */
export function genderToSpeaker(gender: 'male' | 'female'): string {
  return gender === 'male' ? 'itaman' : 'kiriyama';
}
