/* Overlay popup of webOS4 Audio Bridge.
 * webOS 4 (Chromium 53): plain ES5. All work is done by the root controller
 * bin/tv-audio.sh in this app's directory, run through the Homebrew Channel
 * root service. Only fixed commands are sent. */
(function () {
  'use strict';
  var EXEC = 'luna://org.webosbrew.hbchannel.service/exec';
  var MODES = { tv: 1, usb: 1, both: 1 };
  var STATES = { running: 1, starting: 1, restarting: 1, waiting_dac: 1, stopped: 1 };
  var t = I18N.t;
  // file:///media/developer/apps/usr/palm/applications/<id>/index.html -> app dir
  var appDir = decodeURIComponent(location.pathname).replace(/\/[^\/]*$/, '');
  var SCRIPT = /^[\w.\/-]+$/.test(appDir) ? "/bin/sh '" + appDir + "/bin/tv-audio.sh'" : null;

  var panel = document.getElementById('panel');
  var statusEl = document.getElementById('status');
  var buttons = Array.prototype.slice.call(document.querySelectorAll('.choice'));
  var pending = [];       // keep bridges referenced until they answer
  var busy = false, focusIndex = 0, timer = null, closing = false;
  var inflight = false, firstRender = true, lastStatus = null;

  /* One reply per call; gives up after timeoutMs so the popup never waits
   * forever on a service that does not answer. */
  function luna(uri, params, cb, timeoutMs) {
    var bridge, done = false, timer = null;
    function finish(r) {
      if (done) return;
      done = true;
      if (timer) clearTimeout(timer);
      var i = pending.indexOf(bridge);
      if (i >= 0) pending.splice(i, 1);
      cb(r);
    }
    try { bridge = new PalmServiceBridge(); } catch (e) {
      cb({ returnValue: false, errorText: t('noBridge') }); return;
    }
    pending.push(bridge);
    bridge.onservicecallback = function (msg) {
      var r;
      try { r = JSON.parse(msg); } catch (e) { r = { returnValue: false, errorText: String(msg) }; }
      finish(r);
    };
    if (timeoutMs) timer = setTimeout(function () {
      try { bridge.cancel(); } catch (e) { /* not all bridges support cancel */ }
      finish({ returnValue: false, errorText: t('timeout') });
    }, timeoutMs);
    bridge.call(uri, JSON.stringify(params));
  }
  function run(args, cb, timeoutMs) {
    if (!SCRIPT) { cb({ returnValue: false, errorText: appDir }); return; }
    luna(EXEC, { command: SCRIPT + ' ' + args }, cb, timeoutMs || 15000);
  }

  function setStatus(text, error) {
    statusEl.textContent = text;
    statusEl.className = error ? 'error' : '';
  }
  function modeOf(b) { return b.getAttribute('data-mode'); }
  function usable(i) { return !buttons[i].disabled; }
  function focus(i) {
    focusIndex = (i + buttons.length) % buttons.length;
    buttons[focusIndex].focus();
  }
  /* Move focus by step, skipping disabled choices. */
  function move(step) {
    for (var n = 1; n <= buttons.length; n++) {
      var i = ((focusIndex + step * n) % buttons.length + buttons.length) % buttons.length;
      if (usable(i)) { focus(i); return; }
    }
  }
  function render(s) {
    lastStatus = s;
    var unsupported = s.supported === 'unsupported';
    buttons.forEach(function (b, i) {
      var m = modeOf(b), current = m === s.mode;
      // USB-only needs a connected device; both USB modes need capture support.
      var off = (m !== 'tv' && unsupported) || (m === 'usb' && !s.dac);
      b.disabled = off;
      b.className = 'choice' + (current ? ' current' : '') + (off ? ' disabled' : '');
      var desc = b.querySelector('.desc');
      desc.textContent = m === 'usb' && !s.dac ? t('notConnected') : t(desc.getAttribute('data-i18n'));
      if (current && firstRender && !off) focus(i);   // open with the active mode focused
    });
    if (!usable(focusIndex)) move(1);
    firstRender = false;
    if (unsupported) { setStatus(t('unsupported'), true); return; }

    var lines = [];
    if (s.mode === 'tv') lines.push(t('tvOnly'));
    else lines.push(STATES[s.state] ? t(s.state) : s.state);
    if (s.dac) lines[0] += ' · ' + (s.dacName || s.dac);
    else if (s.mode === 'tv') lines[0] += ' · ' + t('noDac');   // other modes already say "waiting"
    var a = s.audio;
    if (a && a.returnValue) {
      var vol = a.muted ? t('muted') : t('volume', a.volume < 0 ? t('fixed') : a.volume);
      if (s.mode !== 'tv' && s.usbMax !== '100') vol += ' · ' + t('usbMax', s.usbMax);
      lines.push(vol);
    }
    if (s.mode === 'usb' && !s.dac) lines.push(t('fallback'));
    setStatus(lines.join('\n'), s.mode === 'usb' && !s.dac);   // TV + USB may wait for a device
  }
  function refresh() {
    if (inflight) return;
    inflight = true;
    run('status-json', function (r) {
      inflight = false;
      if (closing) return;
      if (!r.returnValue) {
        setStatus(t('noService', r.errorText || ''), true);
        return;
      }
      try { render(JSON.parse(r.stdoutString)); } catch (e) {
        setStatus(t('badReply', r.stdoutString || r.stderrString || e), true);
      }
    });
  }
  function close() {
    closing = true;
    if (timer) clearInterval(timer);
    window.close();
  }
  function choose(i) {
    var mode = modeOf(buttons[i]);
    if (busy || !MODES[mode] || !usable(i)) return;
    busy = true; panel.className = 'busy';
    setStatus(t('applying'));
    run('mode ' + mode, function (r) {
      busy = false; panel.className = '';
      if (!r.returnValue) {
        var err = ((r.stderrString || r.errorText || '') + '').trim();
        setStatus(/No USB audio device/.test(err) ? t('needDevice') : t('applyFailed', err), true);
        refresh();
        return;
      }
      refresh();
      setTimeout(close, 1200);
    }, 40000);
  }

  buttons.forEach(function (b, i) {
    b.addEventListener('click', function () { choose(i); });
    b.addEventListener('mouseover', function () { if (usable(i)) focus(i); });
  });
  document.addEventListener('keydown', function (e) {
    switch (e.keyCode) {
    case 38: case 37: move(-1); e.preventDefault(); break;   // up / left
    case 40: case 39: move(1); e.preventDefault(); break;    // down / right
    case 13: choose(focusIndex); e.preventDefault(); break;
    case 461: case 27: case 8: close(); e.preventDefault(); break;   // Back / Esc
    }
  });
  // Relaunching the app while open just refreshes it.
  document.addEventListener('webOSRelaunch', refresh);

  /* Locale: launch parameter {"lang":"ja"} (testing) > TV UI locale > browser. */
  function launchLang() {
    try {
      var sys = window.webOSSystem || window.PalmSystem;
      var p = sys && sys.launchParams ? JSON.parse(sys.launchParams) : null;
      return p && typeof p.lang === 'string' ? p.lang : null;
    } catch (e) { return null; }
  }
  function useLocale(tag) {
    I18N.setLocale(tag);
    I18N.apply();
    if (lastStatus) render(lastStatus);
  }
  var forced = launchLang();
  useLocale(forced || navigator.language);
  if (!forced) {
    luna('luna://com.webos.settingsservice/getSystemSettings', { keys: ['localeInfo'] }, function (r) {
      var ui = r && r.settings && r.settings.localeInfo && r.settings.localeInfo.locales &&
               r.settings.localeInfo.locales.UI;
      if (ui && I18N.resolve(ui) !== document.documentElement.lang) useLocale(ui);
    });
  }
  focus(0);
  refresh();
  timer = setInterval(refresh, 2000);
}());
