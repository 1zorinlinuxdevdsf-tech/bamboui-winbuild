// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

// ==UserScript==
// @name         Scrakk HTML+CSS Exporter
// @namespace    https://scrakk.art
// @version      1.0.0
// @description  Descarga el HTML renderizado y el CSS compilado de la página actual como un único archivo .html (con el CSS inyectado en un <style>), listo para portar con `bui --port --web --to --native`.
// @author       Scrakk
// @match        *://*/*
// @grant        none
// @run-at       document-idle
// ==/UserScript==

(function () {
  'use strict';

  // ---------- CSS collection ----------
  function collectCSS() {
    const chunks = [];
    const sheets = Array.from(document.styleSheets || []);

    for (const sheet of sheets) {
      // Same-origin sheets: read cssRules directly.
      try {
        const rules = sheet.cssRules || sheet.rules;
        if (rules) {
          for (let i = 0; i < rules.length; i++) {
            chunks.push(rules[i].cssText);
          }
          continue;
        }
      } catch (e) {
        // Cross-origin: fall through to fetch below.
      }

      // Cross-origin stylesheet: try to fetch its text (best effort, CORS permitting).
      const href = sheet.href;
      if (href) {
        try {
          // Synchronous-ish via XMLHttpRequest to keep ordering simple.
          const xhr = new XMLHttpRequest();
          xhr.open('GET', href, false);
          xhr.send(null);
          if (xhr.status >= 200 && xhr.status < 300 && xhr.responseText) {
            chunks.push('/* ' + href + ' */\n' + xhr.responseText);
          }
        } catch (e) {
          chunks.push('/* skipped (cross-origin, no CORS): ' + href + ' */');
        }
      }
    }

    // Also inline any <style> tags not already covered (defensive).
    document.querySelectorAll('style').forEach((s) => {
      if (s.textContent && !s.dataset.scrakkExported) {
        chunks.push('/* inline <style> */\n' + s.textContent);
        s.dataset.scrakkExported = '1';
      }
    });

    return chunks.join('\n\n');
  }

  // ---------- HTML serialization ----------
  function buildHTML() {
    const css = collectCSS();

    // Clone the live DOM so we don't mutate the page.
    const clone = document.documentElement.cloneNode(true);

    // Drop scripts (irrelevant for the porter, reduces size).
    clone.querySelectorAll('script').forEach((n) => n.remove());

    // Inject the collected CSS as a single <style> in <head>.
    let head = clone.querySelector('head');
    if (!head) {
      head = document.createElement('head');
      clone.insertBefore(head, clone.firstChild);
    }
    const styleEl = document.createElement('style');
    styleEl.setAttribute('data-scrakk-exported', '1');
    styleEl.textContent = css;
    head.appendChild(styleEl);

    const doctype = '<!DOCTYPE html>\n';
    return doctype + clone.outerHTML;
  }

  // ---------- Download helper ----------
  function download(filename, content, mime) {
    const blob = new Blob([content], { type: mime + ';charset=utf-8' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = filename;
    a.style.display = 'none';
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  function safeName(s) {
    return (s || 'page').replace(/[^a-z0-9._-]+/gi, '_').slice(0, 60);
  }

  // ---------- Trigger ----------
  function runExport() {
    try {
      const html = buildHTML();
      const name = safeName(document.title || location.hostname);
      download(name + '.html', html, 'text/html');
      flash('Exportado: ' + name + '.html');
    } catch (e) {
      console.error('[Scrakk Exporter]', e);
      flash('Error al exportar: ' + (e && e.message ? e.message : e));
    }
  }

  function flash(msg) {
    const el = document.createElement('div');
    el.textContent = msg;
    Object.assign(el.style, {
      position: 'fixed',
      bottom: '16px',
      right: '16px',
      zIndex: '2147483647',
      padding: '10px 14px',
      background: 'rgba(0,0,0,0.85)',
      color: '#fff',
      font: '13px/1.4 system-ui, sans-serif',
      borderRadius: '8px',
      boxShadow: '0 4px 12px rgba(0,0,0,0.4)',
      pointerEvents: 'none',
      transition: 'opacity 0.3s',
    });
    document.body.appendChild(el);
    setTimeout(() => { el.style.opacity = '0'; }, 2200);
    setTimeout(() => el.remove(), 2600);
  }

  // Floating button
  function addFab() {
    if (document.getElementById('scrakk-export-fab')) return;
    const btn = document.createElement('button');
    btn.id = 'scrakk-export-fab';
    btn.textContent = '⬇ HTML+CSS';
    Object.assign(btn.style, {
      position: 'fixed',
      bottom: '16px',
      left: '16px',
      zIndex: '2147483647',
      padding: '8px 12px',
      background: '#111',
      color: '#fff',
      border: '1px solid #444',
      borderRadius: '8px',
      font: '12px/1.2 system-ui, sans-serif',
      cursor: 'pointer',
      opacity: '0.7',
    });
    btn.addEventListener('mouseenter', () => { btn.style.opacity = '1'; });
    btn.addEventListener('mouseleave', () => { btn.style.opacity = '0.7'; });
    btn.addEventListener('click', runExport);
    document.body.appendChild(btn);
  }

  // Keyboard shortcut: Ctrl+Shift+E
  document.addEventListener('keydown', (e) => {
    if (e.ctrlKey && e.shiftKey && (e.key === 'E' || e.key === 'e')) {
      e.preventDefault();
      runExport();
    }
  });

  if (document.body) addFab();
  else document.addEventListener('DOMContentLoaded', addFab);

  // Expose for console use
  window.scrakkExport = runExport;
})();
