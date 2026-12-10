// What the page checks in a firmware file before it sends it, and sending
// it. The clock checks the same again as the file comes in
// (lib/WifiLogic/FirmwareFile.h), so these are for clear words before a long
// upload, not for safety.
import { upload } from './clock.js';
import { BOARDS, size } from './format.js';

const TAG = 'GPSCLK-FW:';
const APP_DESC = [0x32, 0x54, 0xcd, 0xab]; // 0xABCD5432 at byte 32 of an ESP32 app file

const boardName = (board) => BOARDS[board] ?? board;

// The tags in the file: each build has "GPSCLK-FW:<board>:<version>". The
// search text alone is in every build too, with no board after it.
function tags(bytes) {
  // latin1 gives one character per byte, so the places match
  const text = new TextDecoder('latin1').decode(bytes);
  const found = [];
  for (let at = text.indexOf(TAG); at >= 0; at = text.indexOf(TAG, at + 1)) {
    const end = text.indexOf('\0', at);
    const [board, ...version] = text.slice(at + TAG.length, end < 0 ? at + 80 : Math.min(end, at + 80)).split(':');
    if (board && version.length) found.push({ board, version: version.join(':') });
  }
  return found;
}

// `bytes` is the file. `board` is the clock's, `esp32` true for the ESP32
// boards, `max` the largest file the clock takes. Gives { version } when the
// file is fine, else { problem } in words.
export function checkFirmware(bytes, board, esp32, max) {
  if (!bytes.length) return { problem: 'The file is empty.' };
  if (bytes.length > max) return { problem: `The file is ${size(bytes.length)}, and this clock takes at most ${size(max)}.` };
  const factory = { problem: 'This is the factory file. Pick the file without .factory in its name.' };
  // The factory file of the classic ESP32 and the S2 starts with 0xFF up to the bootloader at 0x1000
  if (esp32 && bytes[0] === 0xff) return factory;
  if (bytes[0] !== 0xe9) return { problem: 'This is not a firmware file.' };
  if (esp32 && (bytes.length < 36 || APP_DESC.some((b, i) => bytes[32 + i] !== b))) return factory;
  const found = tags(bytes);
  const mine = found.find((t) => t.board === board);
  if (mine) return { version: mine.version };
  if (found.length) return { problem: `This file is for the ${boardName(found[0].board)}, and this clock is the ${boardName(board)}.` };
  return { problem: 'This file is not firmware for this clock.' };
}

// Sends a firmware file, and tells its progress from 0 to 1. The ESP32
// boards take the file as the body, the D1 mini as a form. Resolves to the
// clock's words. Throws with its reason.
export const sendFirmware = (file, esp32, progress) => upload('/api/firmware', file, !esp32, progress);
