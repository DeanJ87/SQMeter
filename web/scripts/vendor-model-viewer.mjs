// Copies the pinned <model-viewer> build into the docs so sqmeter.dev shows
// the enclosure in 3D itself, like mermaid (spec 024 FR-004: no CDN). The
// bundle includes three.js. The copy is generated and git-ignored; CI runs
// this before `mkdocs build`.
import { copyFileSync, mkdirSync, readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const pkgJson = require.resolve('@google/model-viewer/package.json');
const { version } = JSON.parse(readFileSync(pkgJson, 'utf8'));
const source = join(dirname(pkgJson), 'dist', 'model-viewer.min.js');
const target = join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'docs', 'assets', 'javascripts', 'vendor', 'model-viewer.min.js');

mkdirSync(dirname(target), { recursive: true });
copyFileSync(source, target);
console.log(`@google/model-viewer ${version} -> ${target}`);
