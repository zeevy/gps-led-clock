// The screens, one hash route each, inside the frame.
import { signal } from '@preact/signals';
import { useErrorBoundary } from 'preact/hooks';
import { Frame } from './frame.jsx';
import { Home } from './screens/home.jsx';
import { Alarms } from './screens/alarms.jsx';
import { Reminders } from './screens/reminders.jsx';
import { Message } from './screens/message.jsx';
import { Settings } from './screens/settings.jsx';
import { Wifi } from './screens/wifi.jsx';
import { Hardware } from './screens/hardware.jsx';
import { System } from './screens/system.jsx';
import { Button, Card } from './ui/kit.jsx';
import { withMotion } from './data/motion.js';

// Each screen: its route, its name and icon in the menus, and its view, in
// the order the menus show them. tab: one of the tabs along the foot of a
// phone. A screen without it goes under More there, which shows only when
// such a screen exists.
const SCREENS = [
  { id: '', name: 'Home', icon: 'house', tab: true, view: Home },
  { id: 'alarms', name: 'Alarms', icon: 'alarm-clock', tab: true, view: Alarms },
  { id: 'reminders', name: 'Reminders', icon: 'calendar', tab: true, view: Reminders },
  { id: 'message', name: 'Message', icon: 'message-square', tab: true, view: Message },
  { id: 'settings', name: 'Settings', icon: 'settings', view: Settings },
  { id: 'wifi', name: 'Wi-Fi', icon: 'wifi', view: Wifi },
  { id: 'hardware', name: 'Hardware', icon: 'cable', view: Hardware },
  { id: 'system', name: 'System', icon: 'cpu', view: System },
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
