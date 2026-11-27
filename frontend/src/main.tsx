import { render } from 'preact';

import { App } from './app.tsx';
import './index.css';
import { startSync } from './state.ts';

startSync();
render(<App />, document.getElementById('app')!);
