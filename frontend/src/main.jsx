import { useEffect, useState } from 'react';
import { createRoot } from 'react-dom/client';
import PageReplacement from './components/PageReplacement.jsx';
import './dashboard.css';

async function api(path, method = 'GET', data) {
  const response = await fetch(`/api${path}`, {
    method,
    credentials: 'same-origin',
    headers: data === undefined ? undefined : { 'Content-Type': 'application/json' },
    body: data === undefined ? undefined : JSON.stringify(data),
  });
  if (response.status === 204) return null;
  const result = await response.json().catch(() => ({}));
  if (!response.ok) {
    const error = new Error(result.error || 'The request failed. Please try again.');
    error.status = response.status;
    throw error;
  }
  return result;
}

const emptyTrace = { title: '', reference_string: '' };

function App() {
  const [screen, setScreen] = useState('traces');
  const [user, setUser] = useState(null);
  const [authMode, setAuthMode] = useState('login');
  const [traces, setTraces] = useState(null);
  const [draft, setDraft] = useState(emptyTrace);
  const [busy, setBusy] = useState(true);
  const [error, setError] = useState('');
  const [notice, setNotice] = useState('');

  async function run(action) {
    setBusy(true);
    setError('');
    setNotice('');
    try {
      await action();
    } catch (err) {
      if (err.status === 401 && user) {
        setUser(null);
        setTraces(null);
        setDraft(emptyTrace);
      }
      setError(err.message);
    } finally {
      setBusy(false);
    }
  }

  async function loadTraces() {
    const result = await api('/traces');
    setTraces(result.traces);
  }

  useEffect(() => {
    run(async () => {
      let session;
      try {
        session = await api('/auth/session');
      } catch (err) {
        if (err.status === 401) return;
        throw err;
      }
      setUser(session.user);
      await loadTraces();
    });
  }, []);

  function submitAuth(event) {
    event.preventDefault();
    const fields = Object.fromEntries(new FormData(event.currentTarget));
    run(async () => {
      const session = await api(`/auth/${authMode}`, 'POST', fields);
      setUser(session.user);
      await loadTraces();
    });
  }

  function signOut() {
    run(async () => {
      await api('/auth/logout', 'POST', {});
      setUser(null);
      setTraces(null);
      setDraft(emptyTrace);
      setAuthMode('login');
    });
  }

  function saveTrace(event) {
    event.preventDefault();
    run(async () => {
      const { id, title, reference_string } = draft;
      const saved = await api(id ? `/traces/${id}` : '/traces', id ? 'PATCH' : 'POST',
        { title, reference_string });
      setTraces((items) => id
        ? items.map((item) => item.id === id ? saved : item)
        : [saved, ...(items || [])]);
      setDraft(emptyTrace);
      setNotice(id ? 'Trace updated.' : 'Trace saved.');
    });
  }

  function deleteTrace(trace) {
    if (!window.confirm(`Delete “${trace.title}”?`)) return;
    run(async () => {
      await api(`/traces/${trace.id}`, 'DELETE');
      setTraces((items) => items.filter((item) => item.id !== trace.id));
      if (draft.id === trace.id) setDraft(emptyTrace);
      setNotice('Trace deleted.');
    });
  }

  const register = authMode === 'register';
  return (
    <>
      <header className="topbar">
        <a className="brand" href="/">MemLab</a>
        <nav aria-label="Main navigation">
          <button aria-pressed={screen === 'traces'} onClick={() => setScreen('traces')}>Saved traces</button>
          <button aria-pressed={screen === 'replacement'} onClick={() => setScreen('replacement')}>Page replacement</button>
          <a href="/allocation.html">Memory map</a>
        </nav>
        {user && <button className="secondary" disabled={busy} onClick={signOut}>Log out</button>}
      </header>
      <main>
        {error && <p className="feedback error" role="alert">{error}</p>}
        {notice && <p className="feedback" role="status">{notice}</p>}
        {screen === 'replacement' ? <PageReplacement /> : user ? (
          <>
            <h1>Saved traces</h1>
            <p className="muted">Signed in as {user.name}</p>
            <div className="dashboard">
              <section className="panel">
                <h2>{draft.id ? 'Edit trace' : 'New trace'}</h2>
                <form onSubmit={saveTrace}>
                  <label>Title<input required maxLength={120} value={draft.title}
                    onChange={(event) => setDraft({ ...draft, title: event.target.value })} /></label>
                  <label>Page references<textarea required rows={4} maxLength={1000}
                    placeholder="1, 2, 3, 1, 4" value={draft.reference_string}
                    onChange={(event) => setDraft({ ...draft, reference_string: event.target.value })} /></label>
                  <div className="actions">
                    <button className="primary" disabled={busy || traces === null}>Save trace</button>
                    {draft.id && <button type="button" className="secondary" disabled={busy}
                      onClick={() => setDraft(emptyTrace)}>Cancel</button>}
                  </div>
                </form>
              </section>
              <section className="panel" aria-busy={busy}>
                <h2>Your traces</h2>
                {traces === null ? busy ? <p role="status">Loading saved traces…</p> :
                  <button className="secondary" onClick={() => run(loadTraces)}>Retry</button> :
                  traces.length === 0 ? <p className="muted">You haven’t saved any traces yet.</p> :
                  <ul className="trace-list">
                    {traces.map((trace) => (
                      <li key={trace.id}>
                        <h3>{trace.title}</h3>
                        <code>{trace.reference_string}</code>
                        <div className="actions">
                          <button className="secondary" disabled={busy} onClick={() => setDraft(trace)}>Edit</button>
                          <button className="danger" disabled={busy} onClick={() => deleteTrace(trace)}>Delete</button>
                        </div>
                      </li>
                    ))}
                  </ul>}
              </section>
            </div>
          </>
        ) : (
          <section className="panel auth" aria-busy={busy}>
            <h1>{register ? 'Create an account' : 'Log in'}</h1>
            <p className="muted">Save and manage page reference traces.</p>
            <form key={authMode} onSubmit={submitAuth}>
              {register && <label>Name<input name="name" required maxLength={60} autoComplete="username" /></label>}
              <label>Email<input name="email" type="email" required maxLength={120} autoComplete="email" /></label>
              <label>Password<input name="password" type="password" required minLength={6} maxLength={256}
                autoComplete={register ? 'new-password' : 'current-password'} /></label>
              <button className="primary" disabled={busy}>{busy ? 'Please wait…' : register ? 'Sign up' : 'Log in'}</button>
            </form>
            <button className="text-button" disabled={busy} onClick={() => {
              setError('');
              setAuthMode(register ? 'login' : 'register');
            }}>{register ? 'Back to log in' : 'Create an account'}</button>
          </section>
        )}
      </main>
    </>
  );
}

createRoot(document.getElementById('root')).render(<App />);
