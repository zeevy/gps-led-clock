// The screens, one hash route each, inside the frame.
import { signal } from '@preact/signals';
import { useErrorBoundary } from 'preact/hooks';
import { Frame } from './frame.jsx';
import { Home, HomeBones } from './screens/home.jsx';
import { Alarms, AlarmsBones } from './screens/alarms.jsx';
import { Reminders, RemindersBones } from './screens/reminders.jsx';
import { Message, MessageBones } from './screens/message.jsx';
import { Settings, SettingsBones } from './screens/settings.jsx';
import { Wifi, WifiBones } from './screens/wifi.jsx';
import { Hardware, HardwareBones } from './screens/hardware.jsx';
import { System, SystemBones } from './screens/system.jsx';
import { Button, Card } from './ui/kit.jsx';
import { withMotion } from './data/motion.js';

// Each screen: its route, its name and icon in the menus, and its view, in
// the order the menus show them. tab: one of the tabs along the foot of a
// phone. A screen without it goes under More there, which shows only when
// such a screen exists. bones: its shapes while it waits for the clock.
const SCREENS = [
  { id: '', name: 'Home', icon: 'house', tab: true, view: Home, bones: HomeBones },
  { id: 'alarms', name: 'Alarms', icon: 'alarm-clock', tab: true, view: Alarms, bones: AlarmsBones },
  { id: 'reminders', name: 'Reminders', icon: 'calendar', tab: true, view: Reminders, bones: RemindersBones },
  { id: 'message', name: 'Message', icon: 'message-square', tab: true, view: Message, bones: MessageBones },
  { id: 'settings', name: 'Settings', icon: 'settings', view: Settings, bones: SettingsBones },
  { id: 'wifi', name: 'Wi-Fi', icon: 'wifi', view: Wifi, bones: WifiBones },
  { id: 'hardware', name: 'Hardware', icon: 'cable', view: Hardware, bones: HardwareBones },
  { id: 'system', name: 'System', icon: 'cpu', view: System, bones: SystemBones },
];

const route = signal(location.hash.slice(1));
addEventListener('hashchange', () => withMotion(() => (route.value = location.hash.slice(1))));

export function App() {
  // A fault while a screen is drawn, as from a state this page does not
  // know after the clock took a new firmware: a line and a way out, rather
  // than a blank page. Logged for whoever opens the browser's console.
  const [fault] = useErrorBoundary((e) => console.error(e));
  if (fault) {
    return (
      <main class="mx-auto w-full max-w-5xl p-4">
        <Card>
          <p>This page could not draw what the clock sent.</p>
          <Button icon="refresh-cw" class="mt-4" onClick={() => location.reload()}>
            Reload
          </Button>
        </Card>
      </main>
    );
  }
  const here = SCREENS.find((s) => s.id === route.value) ?? SCREENS[0];
  return (
    <Frame screens={SCREENS} here={here}>
      <here.view />
    </Frame>
  );
}
