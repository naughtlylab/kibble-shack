// The firmware takes POSIX TZ strings. These presets cover common zones; any
// other zone can be typed in as a custom string.

export interface TimeZonePreset {
  label: string;
  tz: string;
  /** IANA names that map to this preset, for suggesting the browser's zone. */
  iana: string[];
}

export const TIME_ZONES: TimeZonePreset[] = [
  { label: 'UTC', tz: 'UTC0', iana: ['UTC', 'Etc/UTC'] },
  { label: 'London, Dublin, Lisbon', tz: 'GMT0BST,M3.5.0/1,M10.5.0', iana: ['Europe/London', 'Europe/Dublin', 'Europe/Lisbon'] },
  {
    label: 'Central Europe (Stockholm, Berlin, Paris)',
    tz: 'CET-1CEST,M3.5.0,M10.5.0/3',
    iana: [
      'Europe/Stockholm', 'Europe/Oslo', 'Europe/Copenhagen', 'Europe/Berlin', 'Europe/Paris',
      'Europe/Amsterdam', 'Europe/Brussels', 'Europe/Madrid', 'Europe/Rome', 'Europe/Vienna',
      'Europe/Zurich', 'Europe/Prague', 'Europe/Warsaw', 'Europe/Budapest',
    ],
  },
  { label: 'Eastern Europe (Helsinki, Athens)', tz: 'EET-2EEST,M3.5.0/3,M10.5.0/4', iana: ['Europe/Helsinki', 'Europe/Athens', 'Europe/Riga', 'Europe/Tallinn', 'Europe/Vilnius', 'Europe/Kyiv'] },
  { label: 'US Eastern', tz: 'EST5EDT,M3.2.0,M11.1.0', iana: ['America/New_York', 'America/Toronto', 'America/Detroit'] },
  { label: 'US Central', tz: 'CST6CDT,M3.2.0,M11.1.0', iana: ['America/Chicago', 'America/Winnipeg'] },
  { label: 'US Mountain', tz: 'MST7MDT,M3.2.0,M11.1.0', iana: ['America/Denver', 'America/Edmonton'] },
  { label: 'US Pacific', tz: 'PST8PDT,M3.2.0,M11.1.0', iana: ['America/Los_Angeles', 'America/Vancouver'] },
  { label: 'Japan', tz: 'JST-9', iana: ['Asia/Tokyo'] },
  { label: 'Sydney, Melbourne', tz: 'AEST-10AEDT,M10.1.0,M4.1.0/3', iana: ['Australia/Sydney', 'Australia/Melbourne'] },
];

/** The preset matching this browser's time zone, if any. */
export function browserPreset(): TimeZonePreset | undefined {
  const zone = Intl.DateTimeFormat().resolvedOptions().timeZone;
  return TIME_ZONES.find((preset) => preset.iana.includes(zone));
}
