// The parts of a list the clock keeps, such as the alarms: its card, and the
// dialog that changes one item.
import { useState } from 'preact/hooks';
import { Button, Card, Modal } from './kit.jsx';

// The list as a card: `add` at the title's end, off while the list is full,
// the rows, or `empty` while there are none, and under them how many there
// are of the `max` the clock keeps. `what` names the items, such as alarms.
// `dialog` is the item open, if one is.
export function ListCard({ title, what, n, max, add, onAdd, empty, dialog, children }) {
  const full = n >= max;
  return (
    <Card
      title={title}
      end={
        <Button small icon="plus" disabled={full} onClick={onAdd}>
          {add}
        </Button>
      }
    >
      {n === 0 ? <p class="text-muted">{empty}</p> : children}
      <p class={`mt-4 text-sm ${full ? 'text-warn' : 'text-muted'}`}>{full ? `The clock keeps ${max} ${what} at most. Delete one to add another.` : `${n} of ${max} ${what}.`}</p>
      {dialog}
    </Card>
  );
}

// One item of a list in a dialog, with Save, and Delete for one already in
// the list. `check()` says what is wrong with the form, or '' when nothing
// is. `item()` is the item from the form. `save(item)` sends the list with
// it, or without it for null. The clock's refusal shows here, as the dialog
// covers the notes.
export function ItemDialog({ title, isNew, check, item, save, onClose, children }) {
  const [busy, setBusy] = useState('');
  const [error, setError] = useState('');
  async function send(which, it) {
    setBusy(which);
    setError('');
    try {
      await save(it);
      onClose();
    } catch (x) {
      setError(x.message);
      setBusy('');
    }
  }
  function submit(e) {
    e.preventDefault();
    const why = check();
    if (why) return setError(why);
    send('save', item());
  }
  return (
    <Modal
      title={title}
      onClose={onClose}
      onSubmit={submit}
      actions={
        <>
          {!isNew && (
            <Button kind="danger" icon="trash-2" class="order-first mr-auto" busy={busy === 'delete'} disabled={!!busy} onClick={() => send('delete', null)}>
              Delete
            </Button>
          )}
          <Button type="submit" busy={busy === 'save'} disabled={!!busy}>
            Save
          </Button>
        </>
      }
    >
      {children}
      {error && <p class="text-sm text-bad">{error}</p>}
    </Modal>
  );
}
