// Message: a short text the clock scrolls now, once or again and again for
// some minutes. While one shows, a card says which and can stop it.
import { useState } from 'preact/hooks';
import { state } from '../data/clock.js';
import { sendMessage, stopMessage } from '../data/act.js';
import { Button, Card, Segmented, SettingRow } from '../ui/kit.jsx';
import { Bone, BoneField, Bones } from '../ui/bones.jsx';
import { ScrollText } from '../ui/fields.jsx';

const ONCE = 'Scroll once';
const REPEAT = 'Repeat for';
// The minutes it can repeat for. The clock takes 0 to 60.
const MINUTES = ['1 min', '5 min', '15 min', '30 min', '60 min'];

export function Message() {
  const msg = state.value.msg;
  return (
    <div class="grid grid-cols-1 gap-4">
      {msg && <Showing msg={msg} />}
      <SendCard />
    </div>
  );
}

// The message screen while the clock's first state is on its way.
export function MessageBones({ label }) {
  return (
    <Bones label={label}>
      <Card title="Send a message">
        <div class="grid gap-4">
          <BoneField />
          <BoneField row={1} />
          <Bone class="h-11 w-28 justify-self-end" row={2} />
        </div>
      </Card>
    </Bones>
  );
}

// The message the clock shows now, or waits to show after an alarm or a
// reminder. `left` is the seconds it still repeats, 0 when it scrolls once.
function Showing({ msg }) {
  const [busy, setBusy] = useState(false);
  async function stop() {
    setBusy(true);
    await stopMessage();
    setBusy(false);
  }
  return (
    <Card title="Showing now">
      <div class="flex flex-wrap items-center justify-between gap-4">
        <div class="grid min-w-0 gap-1">
          <p class="num text-2xl wrap-anywhere" aria-label="Message shown">
            {msg.text}
          </p>
          <p class="text-sm text-muted" aria-label="How long">
            {msg.left > 0 ? `Repeats for ${Math.ceil(msg.left / 60)} min more` : 'Scrolls once'}
          </p>
        </div>
        <Button kind="danger" icon="circle-stop" busy={busy} onClick={stop}>
          Stop
        </Button>
      </div>
    </Card>
  );
}

function SendCard() {
  const [text, setText] = useState('');
  const [how, setHow] = useState(ONCE);
  const [minutes, setMinutes] = useState(MINUTES[1]);
  const [busy, setBusy] = useState(false);
  async function submit(e) {
    e.preventDefault();
    setBusy(true);
    if (await sendMessage(text, how === ONCE ? 0 : parseInt(minutes))) setText('');
    setBusy(false);
  }
  return (
    <Card title="Send a message">
      <form onSubmit={submit}>
        <SettingRow title="Text" note="Letters, digits and plain signs only.">
          <ScrollText label="Message" value={text} onChange={setText} placeholder="Such as TEA IS READY" />
        </SettingRow>
        <SettingRow title="How long" note="The clock beeps once, then scrolls it. A ringing alarm or a reminder goes first.">
          <Segmented label="How long" options={[ONCE, REPEAT]} value={how} onChange={setHow} />
        </SettingRow>
        {how === REPEAT && (
          <SettingRow title="Repeat for" note="The time shows for 5 s between each scroll.">
            <Segmented label="Minutes" options={MINUTES} value={minutes} onChange={setMinutes} />
          </SettingRow>
        )}
        <div class="flex flex-wrap items-center justify-end gap-4 pt-4">
          <p class="mr-auto text-sm text-muted">A new message takes the place of the one before.</p>
          <Button type="submit" icon="send" busy={busy} disabled={!text.trim()}>
            Send
          </Button>
        </div>
      </form>
    </Card>
  );
}
