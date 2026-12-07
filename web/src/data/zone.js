// The time zones the clock takes, and the phone's own zone among them.
import ZONES from './zones.json';

export { ZONES };
export const ZONE_NAMES = Object.keys(ZONES);

// Browsers name some zones by an older or a newer name than the list has.
// Chrome, for one, says Asia/Calcutta for India.
const OTHER_NAMES = {
  'Asia/Calcutta': 'Asia/Kolkata',
  'Asia/Saigon': 'Asia/Ho_Chi_Minh',
  'Asia/Katmandu': 'Asia/Kathmandu',
  'Asia/Rangoon': 'Asia/Yangon',
  'Asia/Dacca': 'Asia/Dhaka',
  'Asia/Thimbu': 'Asia/Thimphu',
  'Asia/Ulan_Bator': 'Asia/Ulaanbaatar',
  'Europe/Kyiv': 'Europe/Kiev',
  'Atlantic/Faeroe': 'Atlantic/Faroe',
  'Pacific/Kanton': 'Pacific/Enderbury',
  'Pacific/Ponape': 'Pacific/Pohnpei',
  'Pacific/Truk': 'Pacific/Chuuk',
  'America/Coral_Harbour': 'America/Atikokan',
  'Africa/Asmera': 'Africa/Asmara',
  UTC: 'Etc/UTC',
};

// The list's name for a zone the browser names, or '' when the list has
// none. A name not known by either way is looked up by its city, as
// America/Indianapolis is America/Indiana/Indianapolis in the list.
export function listName(name) {
  if (!name) return '';
  if (ZONES[name]) return name;
  if (OTHER_NAMES[name]) return OTHER_NAMES[name];
  const city = name.split('/').pop();
  return ZONE_NAMES.find((z) => z.endsWith(`/${city}`)) ?? '';
}

// The phone's own time zone, by the list's name for it.
export function phoneZone() {
  try {
    return listName(Intl.DateTimeFormat().resolvedOptions().timeZone);
  } catch {
    return '';
  }
}
