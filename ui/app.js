(() => {
  'use strict';

  const $ = (id) => document.getElementById(id);
  const SVG_NS = 'http://www.w3.org/2000/svg';
  const prefersReducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  const state = {
    token: sessionStorage.getItem('railToken') || '',
    user: null,
    trains: [],
    network: { stations: [], tracks: [] },
    activeSeatTrain: null,
    selectedSeatLabel: 'auto',
    routeStops: [],
    routeCursor: 0,
    routeReversed: false,
    myTicketsSorted: false,
    routeAnimFrame: null
  };

  const STATION_COORDS = {
    Karachi: [110, 355],
    Hyderabad: [190, 315],
    Sukkur: [275, 260],
    Multan: [395, 220],
    Faisalabad: [470, 155],
    Lahore: [585, 165],
    Rawalpindi: [645, 95],
    Peshawar: [735, 50]
  };

  function el(tag, className, text) {
    const node = document.createElement(tag);
    if (className) node.className = className;
    if (text !== undefined && text !== null) node.textContent = String(text);
    return node;
  }

  function fmtNum(n) {
    const v = Number(n);
    return Number.isFinite(v) ? v.toLocaleString('en-US') : String(n);
  }

  function sentenceLabel(raw) {
    const s = String(raw || '');
    if (s === 'CONFIRMED') return 'Confirmed';
    if (s === 'WAITING') return 'Waitlist';
    if (s === 'BUSINESS') return 'Business';
    if (s === 'ECONOMY') return 'Economy';
    if (s === 'ADMIN') return 'Admin';
    if (s === 'PASSENGER') return 'Passenger';
    return s.charAt(0).toUpperCase() + s.slice(1).toLowerCase();
  }

  function makeCorridorTrack() {
    const track = el('span', 'corridor-track');
    track.setAttribute('aria-hidden', 'true');
    track.appendChild(el('i', 'corridor-dot origin'));
    track.appendChild(el('b', 'corridor-bar'));
    track.appendChild(el('i', 'corridor-dot dest'));
    return track;
  }

  function svgEl(tag, attrs = {}) {
    const node = document.createElementNS(SVG_NS, tag);
    for (const [k, v] of Object.entries(attrs)) {
      node.setAttribute(k, String(v));
    }
    return node;
  }

  function toast(message, kind = '') {
    const stack = $('toastStack');
    const item = el('div', `toast ${kind}`.trim(), message);
    stack.appendChild(item);
    setTimeout(() => item.remove(), 4000);
  }

  async function api(path, postData) {
    const opts = { headers: { 'X-Token': state.token } };
    if (postData !== undefined && postData !== null) {
      opts.method = 'POST';
      opts.body = new URLSearchParams(postData);
    }
    const res = await fetch(path, opts);
    return res.json();
  }

  // ---------- Navigation & Scroll Reveals (always runs first) ----------
  function initNavigationAndReveals() {
    if (!prefersReducedMotion && 'IntersectionObserver' in window) {
      document.documentElement.classList.add('anim-ready');
      const io = new IntersectionObserver((entries) => {
        entries.forEach((entry) => {
          if (entry.isIntersecting) {
            entry.target.classList.add('in');
            io.unobserve(entry.target);
          }
        });
      }, { threshold: 0.05 });
      document.querySelectorAll('.reveal').forEach((node) => io.observe(node));
      setTimeout(() => {
        document.querySelectorAll('.reveal:not(.in)').forEach((node) => {
          if (node.getBoundingClientRect().top < window.innerHeight * 1.1) {
            node.classList.add('in');
          }
        });
      }, 350);
    } else {
      document.querySelectorAll('.reveal').forEach((node) => node.classList.add('in'));
    }

    const navLinks = Array.from(document.querySelectorAll('.nav-link'));
    const sections = ['departures', 'network', 'tickets', 'admin']
      .map((id) => $(id))
      .filter(Boolean);

    const updateNav = () => {
      const y = window.scrollY + 140;
      let currentId = 'departures';
      for (const sec of sections) {
        if (!sec.hidden && sec.offsetTop <= y) currentId = sec.id;
      }
      navLinks.forEach((a) => {
        a.classList.toggle('active', a.getAttribute('href') === `#${currentId}`);
      });
    };
    window.addEventListener('scroll', updateNav, { passive: true });
  }

  // ---------- Quick Booking Deck & Live Stats ----------
  function setStat(id, val) {
    const node = $(id);
    if (node) node.textContent = String(val);
  }

  function initBookingPanel() {
    const tabs = [
      ['quickTabBook', 'quickPaneBook'],
      ['quickTabPnr', 'quickPanePnr'],
      ['quickTabTime', 'quickPaneTime']
    ];
    tabs.forEach(([tid, pid]) => {
      const tb = $(tid);
      if (!tb) return;
      tb.onclick = () => {
        tabs.forEach(([t2, p2]) => {
          const b2 = $(t2), pane2 = $(p2);
          if (b2) b2.classList.toggle('active', t2 === tid);
          if (pane2) pane2.hidden = (p2 !== pid);
        });
      };
    });

    const swapBtn = $('quickSwapBtn');
    if (swapBtn) {
      swapBtn.onclick = () => {
        const qf = $('quickFrom'), qt = $('quickTo');
        if (!qf || !qt) return;
        const tmp = qf.value;
        qf.value = qt.value;
        qt.value = tmp;
      };
    }

    const searchBtn = $('quickSearchBtn');
    if (searchBtn) {
      searchBtn.onclick = async () => {
        $('filterFrom').value = $('quickFrom').value;
        $('filterTo').value = $('quickTo').value;
        $('sortSelect').value = $('quickSort').value;
        $('searchTrainId').value = '';
        await loadTrains();
        $('departures').scrollIntoView({ behavior: 'smooth' });
      };
    }

    const pnrBtn = $('quickPnrBtn');
    if (pnrBtn) {
      pnrBtn.onclick = () => {
        const val = $('quickPnr').value.trim();
        if (!val) {
          toast('Enter a PNR number first', 'error');
          return;
        }
        $('lookupPnrInput').value = val;
        $('tickets').scrollIntoView({ behavior: 'smooth' });
        $('lookupPnrBtn').click();
      };
    }

    const timeBtn = $('quickTimeBtn');
    if (timeBtn) {
      timeBtn.onclick = async () => {
        const val = $('quickTime').value.trim() || '0800';
        $('nextDepTime').value = val;
        await loadNextDepartures();
        $('departures').scrollIntoView({ behavior: 'smooth' });
      };
    }
  }

  // ---------- Auth & Notifications ----------
  function showNotifications(list) {
    const box = $('sidebarNotifs');
    const target = $('notifList');
    if (!list || list.length === 0) {
      box.hidden = true;
      target.textContent = '';
      return;
    }
    box.hidden = false;
    target.textContent = '';
    list.forEach((msg) => {
      target.appendChild(el('div', 'stack-item', msg));
      toast(msg, 'good');
    });
  }

  function updateAccountUI(user) {
    state.user = user || null;
    const isMember = !!user;
    $('guestActions').hidden = isMember;
    $('userChip').hidden = !isMember;
    $('sidebarGuestNote').hidden = isMember;

    const isAdmin = !!(user && user.role === 'ADMIN');
    $('navAdmin').hidden = !isAdmin;
    $('admin').hidden = !isAdmin;

    if (user) {
      $('userName').textContent = user.name;
      $('userRole').textContent = sentenceLabel(user.role);
      if (user.notifications && user.notifications.length) {
        showNotifications(user.notifications);
      }
      if (isAdmin) loadAdminOverview();
    } else {
      $('sidebarNotifs').hidden = true;
    }
    loadTrains();
    loadMyTickets();
  }

  function openAuthModal(tab = 'login') {
    $('authModal').hidden = false;
    const isLogin = tab === 'login';
    $('loginForm').hidden = !isLogin;
    $('registerForm').hidden = isLogin;
    $('authTabLogin').className = isLogin ? 'btn btn-sm btn-dark' : 'btn btn-sm btn-secondary';
    $('authTabRegister').className = !isLogin ? 'btn btn-sm btn-dark' : 'btn btn-sm btn-secondary';
  }

  $('openLoginBtn').onclick = () => openAuthModal('login');
  $('openRegisterBtn').onclick = () => openAuthModal('register');
  $('sidebarSignInBtn').onclick = () => openAuthModal('login');
  $('closeAuthModal').onclick = () => { $('authModal').hidden = true; };
  $('authTabLogin').onclick = () => openAuthModal('login');
  $('authTabRegister').onclick = () => openAuthModal('register');

  $('loginForm').onsubmit = async (e) => {
    e.preventDefault();
    const form = new FormData(e.target);
    const ans = await api('/api/login', {
      username: form.get('username'),
      password: form.get('password')
    });
    if (!ans.ok) {
      toast(ans.message || 'Sign in failed', 'error');
      return;
    }
    state.token = ans.token;
    sessionStorage.setItem('railToken', state.token);
    e.target.reset();
    $('authModal').hidden = true;
    updateAccountUI(ans);
    toast(`Signed in as ${ans.name}`, 'good');
  };

  $('registerForm').onsubmit = async (e) => {
    e.preventDefault();
    const form = new FormData(e.target);
    const ans = await api('/api/register', {
      name: form.get('name'),
      username: form.get('username'),
      password: form.get('password')
    });
    if (!ans.ok) {
      toast(ans.message || 'Registration failed', 'error');
      return;
    }
    e.target.reset();
    openAuthModal('login');
    toast(ans.message, 'good');
  };

  $('logoutBtn').onclick = async () => {
    await api('/api/logout', {});
    state.token = '';
    sessionStorage.removeItem('railToken');
    updateAccountUI(null);
    toast('Signed out');
  };

  // ---------- Departures & Trains ----------
  function populateStationSelects(stations) {
    const filterFrom = $('filterFrom');
    const filterTo = $('filterTo');
    const prevFrom = filterFrom.value;
    const prevTo = filterTo.value;

    [filterFrom, filterTo].forEach((sel, idx) => {
      sel.textContent = '';
      sel.appendChild(el('option', '', 'All stations')).value = '';
      stations.forEach((s) => {
        const opt = el('option', '', s);
        opt.value = s;
        sel.appendChild(opt);
      });
      sel.value = idx === 0 ? prevFrom : prevTo;
    });

    ['quickFrom', 'quickTo'].forEach((id) => {
      const sel = $(id);
      if (!sel) return;
      const prev = sel.value;
      sel.textContent = '';
      sel.appendChild(el('option', '', 'Any station')).value = '';
      stations.forEach((s) => {
        const opt = el('option', '', s);
        opt.value = s;
        sel.appendChild(opt);
      });
      sel.value = prev;
    });

    ['routeFrom', 'routeTo', 'adminTrainSource', 'adminTrainDest', 'adminTrackFrom', 'adminTrackTo', 'adminRemoveStationSelect'].forEach((id) => {
      const sel = $(id);
      if (!sel) return;
      const old = sel.value;
      sel.textContent = '';
      stations.forEach((s) => {
        const opt = el('option', '', s);
        opt.value = s;
        sel.appendChild(opt);
      });
      if (old && stations.includes(old)) {
        sel.value = old;
      } else if ((id === 'routeTo' || id === 'adminTrainDest' || id === 'adminTrackTo') && stations.length > 1) {
        sel.value = stations[stations.length - 1];
      }
    });
  }

  function renderTrains(trains) {
    const grid = $('trainsGrid');
    grid.textContent = '';

    if (!trains || trains.length === 0) {
      grid.appendChild(el('div', 'empty-box', 'No matching trains found'));
      return;
    }

    const isAdmin = state.user && state.user.role === 'ADMIN';

    trains.forEach((t) => {
      const row = el('article', 'train-row');

      const left = el('div');
      left.appendChild(el('div', 'dep-time', t.departure));
      left.appendChild(el('div', 'dep-id', `Train ${t.id}`));
      row.appendChild(left);

      const main = el('div', 'train-main');
      main.appendChild(el('h3', '', t.name));

      const corridor = el('div', 'train-corridor');
      corridor.appendChild(el('b', '', t.source));
      corridor.appendChild(makeCorridorTrack());
      corridor.appendChild(el('b', '', t.destination));
      main.appendChild(corridor);

      const tags = el('div', 'train-tags');
      if (t.seats > 2) {
        tags.appendChild(el('span', 'pill pill-ok', `${fmtNum(t.seats)} seats available`));
      } else if (t.seats > 0) {
        tags.appendChild(el('span', 'pill pill-warn', `${fmtNum(t.seats)} seat${t.seats === 1 ? '' : 's'} left`));
      } else {
        tags.appendChild(el('span', 'pill pill-bad', 'Full · Waitlist open'));
      }
      tags.appendChild(el('span', 'pill', `Business Rs ${fmtNum(Math.floor(t.fare * 3 / 2))}`));
      main.appendChild(tags);
      row.appendChild(main);

      const right = el('div', 'train-right');
      right.appendChild(el('div', 'fare-amt', `Rs ${fmtNum(t.fare)}`));

      const actions = el('div', 'row-actions');
      const stopsBtn = el('button', 'btn btn-secondary btn-sm', 'Stops');
      stopsBtn.type = 'button';
      stopsBtn.onclick = () => openRouteModal(t.id);
      actions.appendChild(stopsBtn);

      const bookBtn = el('button', t.seats > 0 ? 'btn btn-primary btn-sm' : 'btn btn-dark btn-sm', t.seats > 0 ? 'Book' : 'Waitlist');
      bookBtn.type = 'button';
      bookBtn.onclick = () => openSeatModal(t);
      actions.appendChild(bookBtn);

      if (isAdmin) {
        const delBtn = el('button', 'btn btn-danger btn-sm', 'Remove');
        delBtn.type = 'button';
        delBtn.onclick = async () => {
          const ans = await api('/api/admin/trains/remove', { id: t.id });
          toast(ans.message, ans.ok ? 'good' : 'error');
          if (ans.ok) {
            loadTrains();
            loadAdminOverview();
          }
        };
        actions.appendChild(delBtn);
      }

      right.appendChild(actions);
      row.appendChild(right);
      grid.appendChild(row);
    });
  }

  async function loadTrains() {
    const params = new URLSearchParams();
    if ($('sortSelect').value) params.set('sort', $('sortSelect').value);
    if ($('filterFrom').value) params.set('from', $('filterFrom').value);
    if ($('filterTo').value) params.set('to', $('filterTo').value);
    if ($('searchTrainId').value.trim()) params.set('id', $('searchTrainId').value.trim());

    try {
      const qs = params.toString();
      const data = await api(`/api/trains${qs ? '?' + qs : ''}`);
      state.trains = data.trains || [];
      if (!$('filterFrom').value && !$('filterTo').value && !$('searchTrainId').value.trim()) {
        setStat('statTrains', fmtNum(state.trains.length));
      }
      renderTrains(state.trains);
    } catch {
      $('trainsGrid').textContent = '';
      $('trainsGrid').appendChild(el('div', 'empty-box', 'Cannot reach server on port 8080'));
    }
  }

  async function loadNextDepartures() {
    const timeVal = $('nextDepTime').value.trim() || '0800';
    const box = $('nextDepResults');
    const data = await api(`/api/departures/next?time=${encodeURIComponent(timeVal)}`);
    box.textContent = '';
    if (!data.ok) {
      box.appendChild(el('p', '', data.message));
      return;
    }
    if (!data.departures || data.departures.length === 0) {
      box.appendChild(el('div', 'empty-box', 'No scheduled trains'));
      return;
    }
    data.departures.forEach((d) => {
      const item = el('div', 'next-item');
      const left = el('div');
      left.appendChild(el('strong', 'next-train-name', d.name));
      left.appendChild(el('div', 'next-train-sub', `Train ${d.trainId}${d.nextDay ? ' · Next day' : ''}`));
      item.appendChild(left);
      item.appendChild(el('span', 'mono-tag', d.departure));
      box.appendChild(item);
    });
  }

  $('applyFiltersBtn').onclick = loadTrains;
  $('resetFiltersBtn').onclick = () => {
    $('filterFrom').value = '';
    $('filterTo').value = '';
    $('sortSelect').value = '';
    $('searchTrainId').value = '';
    loadTrains();
  };
  $('refreshTrainsBtn').onclick = loadTrains;
  $('findNextDepBtn').onclick = loadNextDepartures;

  // ---------- Train Coach Seat Diagram Modal ----------
  function syncCoachPreview() {
    if (!state.activeSeatTrain) return;
    const cls = $('bookClassSelect').value;
    const base = state.activeSeatTrain.fare;
    const fare = cls === 'BUSINESS' ? Math.floor(base * 3 / 2) : base;
    $('bookFarePreview').textContent = `Rs ${fmtNum(fare)}`;

    const econBar = $('coachBarEcon');
    const bizBar = $('coachBarBiz');
    if (econBar && bizBar) {
      econBar.classList.toggle('active', cls !== 'BUSINESS');
      bizBar.classList.toggle('active', cls === 'BUSINESS');
    }
  }

  $('bookClassSelect').onchange = syncCoachPreview;
  $('closeSeatModal').onclick = () => { $('seatModal').hidden = true; };

  async function openSeatModal(train) {
    state.activeSeatTrain = train;
    state.selectedSeatLabel = 'auto';
    $('seatModalTitle').textContent = `${train.name} — Coach diagram`;
    $('seatModalSub').textContent = `${train.source} to ${train.destination} · ${train.departure}`;
    syncCoachPreview();
    $('seatModal').hidden = false;

    const coach = $('seatCoachContainer');
    coach.textContent = 'Loading coach layout';
    const data = await api(`/api/trains/seats?id=${train.id}`);
    coach.textContent = '';

    if (!data.ok) {
      coach.textContent = data.message || 'Unable to load seats';
      return;
    }

    if (data.train.seats === 0) {
      $('selectedSeatNote').textContent = `Coach full (${fmtNum(data.waitCount)} in waiting queue)`;
      $('confirmBookingBtn').textContent = 'Join waiting list';
    } else {
      $('selectedSeatNote').textContent = 'Auto-assign first free seat, or select a seat below';
      $('confirmBookingBtn').textContent = 'Confirm booking';
    }

    for (let r = 0; r < data.rows; r++) {
      const rowDiv = el('div', 'seat-row');
      for (let c = 0; c < data.cols; c++) {
        if (c === 2) rowDiv.appendChild(el('div', 'aisle', String(r + 1)));
        const seatObj = data.seats[r * data.cols + c];
        if (!seatObj) {
          rowDiv.appendChild(el('div'));
          continue;
        }
        const posKind = (c === 0 || c === 3) ? 'Window' : 'Aisle';
        const btn = el('button', 'seat-btn', seatObj.label);
        btn.type = 'button';
        btn.title = `${seatObj.label} · ${posKind} · Row ${r + 1}`;
        btn.disabled = seatObj.taken;
        btn.onclick = () => {
          coach.querySelectorAll('.seat-btn.selected').forEach((b) => b.classList.remove('selected'));
          btn.classList.add('selected');
          state.selectedSeatLabel = seatObj.label;
          $('selectedSeatNote').textContent = `Seat ${seatObj.label} · ${posKind} · Row ${r + 1}`;
        };
        rowDiv.appendChild(btn);
      }
      coach.appendChild(rowDiv);
    }
  }

  $('confirmBookingBtn').onclick = async () => {
    if (!state.user) {
      $('seatModal').hidden = true;
      openAuthModal('login');
      toast('Sign in to book a ticket', 'error');
      return;
    }
    const ans = await api('/api/book', {
      trainId: state.activeSeatTrain.id,
      travelClass: $('bookClassSelect').value,
      seat: state.selectedSeatLabel
    });
    if (!ans.ok) {
      toast(ans.message || 'Booking failed', 'error');
      return;
    }
    $('seatModal').hidden = true;
    toast(ans.message, 'good');
    await loadTrains();
    await loadMyTickets();
    if (state.user.role === 'ADMIN') loadAdminOverview();
  };

  // ---------- Train Route Modal ----------
  function renderRouteStepper() {
    const box = $('routeStepperList');
    box.textContent = '';
    const stops = state.routeReversed ? [...state.routeStops].reverse() : state.routeStops;
    stops.forEach((s, i) => {
      const row = el('div', `stop-row${i === state.routeCursor ? ' current' : ''}`);
      row.appendChild(el('strong', '', `${i + 1}. ${s.station}`));
      row.appendChild(el('span', 'mono-tag', `${fmtNum(s.km)} km`));
      box.appendChild(row);
    });
  }

  async function openRouteModal(trainId) {
    $('routeModal').hidden = false;
    $('routeStepperList').textContent = 'Loading route';
    const data = await api(`/api/trains/route?id=${trainId}`);
    if (!data.ok) {
      $('routeStepperList').textContent = data.message;
      return;
    }
    state.routeStops = data.stops || [];
    state.routeCursor = 0;
    state.routeReversed = false;
    $('routeModalTitle').textContent = `${data.train.name} — Stops`;
    $('routeModalSub').textContent = `${fmtNum(data.totalKm)} km total distance`;
    renderRouteStepper();
  }

  $('closeRouteModal').onclick = () => { $('routeModal').hidden = true; };
  $('prevStopBtn').onclick = () => {
    if (state.routeCursor > 0) { state.routeCursor--; renderRouteStepper(); }
  };
  $('nextStopBtn').onclick = () => {
    if (state.routeCursor < state.routeStops.length - 1) { state.routeCursor++; renderRouteStepper(); }
  };
  $('reverseRouteBtn').onclick = () => {
    state.routeReversed = !state.routeReversed;
    state.routeCursor = 0;
    renderRouteStepper();
  };

  // ---------- Network Map & Animated Path Train ----------
  function getStationPos(name, index, total) {
    if (STATION_COORDS[name]) return STATION_COORDS[name];
    const angle = (index / Math.max(total, 1)) * Math.PI * 2;
    return [Math.round(410 + Math.cos(angle) * 280), Math.round(205 + Math.sin(angle) * 145)];
  }

  function stopRouteTrainAnim() {
    if (state.routeAnimFrame) {
      cancelAnimationFrame(state.routeAnimFrame);
      state.routeAnimFrame = null;
    }
  }

  function renderNetworkMap(highlightNames = []) {
    stopRouteTrainAnim();
    const svg = $('networkSvg');
    svg.textContent = '';

    const stations = state.network.stations || [];
    const tracks = state.network.tracks || [];
    $('networkCounts').textContent = `${fmtNum(stations.length)} stations · ${fmtNum(tracks.length)} tracks`;

    const coords = {};
    stations.forEach((s, i) => { coords[s] = getStationPos(s, i, stations.length); });

    const activeEdges = new Set();
    for (let i = 0; i < highlightNames.length - 1; i++) {
      activeEdges.add(`${highlightNames[i]}|${highlightNames[i + 1]}`);
      activeEdges.add(`${highlightNames[i + 1]}|${highlightNames[i]}`);
    }
    const activeNodes = new Set(highlightNames);

    tracks.forEach((tr) => {
      const p1 = coords[tr.from];
      const p2 = coords[tr.to];
      if (!p1 || !p2) return;
      const isHot = activeEdges.has(`${tr.from}|${tr.to}`);
      svg.appendChild(svgEl('line', {
        x1: p1[0], y1: p1[1], x2: p2[0], y2: p2[1],
        class: `map-edge${isHot ? ' active' : ''}`
      }));
      const mx = (p1[0] + p2[0]) / 2;
      const my = (p1[1] + p2[1]) / 2 - 7;
      const label = svgEl('text', { x: mx, y: my, 'text-anchor': 'middle', class: 'map-km' });
      label.textContent = `${fmtNum(tr.km)} km`;
      svg.appendChild(label);
    });

    if (highlightNames.length >= 2) {
      const pts = highlightNames.map((n) => coords[n]).filter(Boolean);
      if (pts.length >= 2) {
        if (!prefersReducedMotion) {
          const marker = svgEl('g');
          marker.appendChild(svgEl('rect', { x: -12, y: -5.5, width: 24, height: 11, rx: 4, fill: '#18181b' }));
          marker.appendChild(svgEl('rect', { x: -7, y: -2.5, width: 14, height: 5, rx: 2, fill: '#ffffff', opacity: '0.88' }));
          marker.appendChild(svgEl('circle', { cx: 8, cy: 0, r: 2, fill: '#5b1a2c' }));
          svg.appendChild(marker);

          const segs = [];
          let totalLen = 0;
          for (let i = 0; i < pts.length - 1; i++) {
            const dx = pts[i + 1][0] - pts[i][0];
            const dy = pts[i + 1][1] - pts[i][1];
            const len = Math.hypot(dx, dy);
            segs.push({ p1: pts[i], p2: pts[i + 1], len, angle: Math.atan2(dy, dx) * (180 / Math.PI) });
            totalLen += len;
          }
          const t0 = performance.now();
          const dur = Math.max(900, Math.min(1800, totalLen * 3.5));
          const step = (now) => {
            if (!svg.contains(marker)) return;
            const raw = Math.min(1, (now - t0) / dur);
            const eased = 1 - Math.pow(1 - raw, 3);
            let dist = eased * totalLen;
            let seg = segs[0];
            for (const s of segs) {
              if (dist <= s.len || s === segs[segs.length - 1]) { seg = s; break; }
              dist -= s.len;
            }
            const f = seg.len > 0 ? Math.min(1, dist / seg.len) : 0;
            const x = seg.p1[0] + (seg.p2[0] - seg.p1[0]) * f;
            const y = seg.p1[1] + (seg.p2[1] - seg.p1[1]) * f;
            marker.setAttribute('transform', `translate(${x.toFixed(1)}, ${y.toFixed(1)}) rotate(${seg.angle.toFixed(1)})`);
            if (raw < 1) {
              state.routeAnimFrame = requestAnimationFrame(step);
            } else {
              state.routeAnimFrame = null;
            }
          };
          state.routeAnimFrame = requestAnimationFrame(step);
        }
      }
    }

    stations.forEach((s) => {
      const p = coords[s];
      if (!p) return;
      const isHot = activeNodes.has(s);
      const node = svgEl('circle', {
        cx: p[0], cy: p[1], r: isHot ? 8.5 : 6,
        class: `map-node${isHot ? ' active' : ''}`
      });
      node.onclick = () => {
        if ($('routeFrom').value !== s) $('routeTo').value = s;
      };
      svg.appendChild(node);

      const txt = svgEl('text', {
        x: p[0], y: p[1] - 12, 'text-anchor': 'middle',
        class: `map-label${isHot ? ' active' : ''}`
      });
      txt.textContent = s;
      svg.appendChild(txt);
    });
  }

  async function loadNetwork() {
    const data = await api('/api/network');
    if (!data.ok) return;
    state.network = { stations: data.stations || [], tracks: data.tracks || [] };
    setStat('statStations', fmtNum(state.network.stations.length));
    const totalKm = state.network.tracks.reduce((sum, t) => sum + (Number(t.km) || 0), 0);
    setStat('statKm', fmtNum(totalKm));
    populateStationSelects(state.network.stations);
    renderNetworkMap();
  }

  async function loadSearchHistory() {
    const box = $('searchHistoryList');
    const data = await api('/api/searches');
    box.textContent = '';
    if (!state.user) {
      box.appendChild(el('div', 'empty-box empty-box-sm', 'Sign in to view recent searches'));
      return;
    }
    if (!data.items || data.items.length === 0) {
      box.appendChild(el('div', 'empty-box empty-box-sm', 'No recent searches yet'));
      return;
    }
    data.items.forEach((item) => {
      box.appendChild(el('div', 'stack-item', item));
    });
  }

  $('computeRouteBtn').onclick = async () => {
    const from = $('routeFrom').value;
    const to = $('routeTo').value;
    const mode = $('routeMode').value;
    const data = await api(`/api/route?from=${encodeURIComponent(from)}&to=${encodeURIComponent(to)}&mode=${encodeURIComponent(mode)}`);
    if (!data.ok) {
      toast(data.message || 'Route calculation failed', 'error');
      return;
    }
    $('routeResultBox').hidden = false;
    $('routeMetaTitle').textContent = `${data.mode} · ${fmtNum(data.km)} km`;
    $('routeFareEst').textContent = `Est. Rs ${fmtNum(data.fare)}`;
    $('routeStatsText').textContent = `${fmtNum(data.tracks)} track segment${data.tracks === 1 ? '' : 's'} from ${from} to ${to}`;

    const chips = $('routeStopsList');
    chips.textContent = '';
    const names = [];
    (data.path || []).forEach((stop, i) => {
      names.push(stop.station);
      if (i > 0) chips.appendChild(el('span', 'chip-sep', '→'));
      chips.appendChild(el('span', 'stop-chip', `${stop.station} · ${fmtNum(stop.km)} km`));
    });

    renderNetworkMap(names);
    loadSearchHistory();
  };

  $('popSearchBtn').onclick = async () => {
    const ans = await api('/api/searches/pop', {});
    toast(ans.ok ? `Removed: ${ans.removed}` : ans.message, ans.ok ? 'good' : 'error');
    if (ans.ok) loadSearchHistory();
  };

  // ---------- Tickets, Lookup & Undo ----------
  function renderTicketCard(t, allowCancel = true) {
    const card = el('article', 'pass-card');

    const head = el('div', 'pass-head');
    head.appendChild(el('span', 'pass-pnr', `PNR ${t.pnr}`));
    head.appendChild(el('span', `pill ${t.status === 'CONFIRMED' ? 'pill-ok' : 'pill-warn'}`, sentenceLabel(t.status)));
    card.appendChild(head);

    const route = el('div', 'pass-route');
    route.appendChild(el('span', '', t.source));
    route.appendChild(makeCorridorTrack());
    route.appendChild(el('span', '', t.destination));
    card.appendChild(route);

    const grid = el('div', 'pass-grid');
    const c1 = el('div'); c1.appendChild(el('span', '', 'Train')); c1.appendChild(document.createTextNode(`#${t.trainId}`));
    const c2 = el('div'); c2.appendChild(el('span', '', 'Seat')); c2.appendChild(document.createTextNode(`${sentenceLabel(t.travelClass)} · ${t.seatLabel}`));
    const c3 = el('div'); c3.appendChild(el('span', '', 'Fare')); c3.appendChild(document.createTextNode(`Rs ${fmtNum(t.fare)}`));
    grid.append(c1, c2, c3);
    card.appendChild(grid);

    if (allowCancel) {
      const foot = el('div', 'pass-foot');
      const who = el('span', 'pass-passenger', t.passengerName);
      foot.appendChild(who);
      const cancelBtn = el('button', 'btn btn-danger btn-sm', 'Cancel');
      cancelBtn.type = 'button';
      cancelBtn.onclick = async () => {
        const ans = await api('/api/tickets/cancel', { pnr: t.pnr });
        toast(ans.message, ans.ok ? 'good' : 'error');
        if (ans.ok) {
          loadTrains();
          loadMyTickets();
          if (state.user && state.user.role === 'ADMIN') loadAdminOverview();
        }
      };
      foot.appendChild(cancelBtn);
      card.appendChild(foot);
    }
    return card;
  }

  async function loadMyTickets() {
    const grid = $('myTicketsGrid');
    const stackBox = $('undoStackPills');
    grid.textContent = '';

    if (!state.user) {
      grid.appendChild(el('div', 'empty-box', 'Sign in to view your tickets'));
      stackBox.textContent = '';
      stackBox.appendChild(el('span', 'mono-tag', 'Sign in required'));
      return;
    }

    const qs = state.myTicketsSorted ? '?sort=fare' : '';
    const data = await api(`/api/tickets/my${qs}`);
    if (!data.ok) {
      grid.appendChild(el('div', 'empty-box', data.message || 'Unable to load tickets'));
      return;
    }

    stackBox.textContent = '';
    if (!data.undoStack || data.undoStack.length === 0) {
      stackBox.appendChild(el('span', 'mono-tag', 'None'));
    } else {
      data.undoStack.forEach((pnr) => {
        stackBox.appendChild(el('span', 'mono-tag', `PNR ${pnr}`));
      });
    }

    if (!data.tickets || data.tickets.length === 0) {
      grid.appendChild(el('div', 'empty-box', 'No tickets booked yet'));
      return;
    }
    data.tickets.forEach((t) => grid.appendChild(renderTicketCard(t, true)));
  }

  $('sortMyTicketsBtn').onclick = () => {
    state.myTicketsSorted = !state.myTicketsSorted;
    $('sortMyTicketsBtn').textContent = state.myTicketsSorted ? 'Default order' : 'Sort by fare';
    loadMyTickets();
  };

  $('undoBookingBtn').onclick = async () => {
    const ans = await api('/api/tickets/undo', {});
    toast(ans.message, ans.ok ? 'good' : 'error');
    if (ans.ok) {
      loadTrains();
      loadMyTickets();
      if (state.user && state.user.role === 'ADMIN') loadAdminOverview();
    }
  };

  $('lookupPnrBtn').onclick = async () => {
    const pnr = $('lookupPnrInput').value.trim();
    const box = $('lookupResultBox');
    if (!pnr) return;
    const ans = await api(`/api/tickets/lookup?pnr=${encodeURIComponent(pnr)}`);
    box.hidden = false;
    box.textContent = '';
    if (!ans.ok) {
      box.textContent = ans.message;
      return;
    }
    box.appendChild(renderTicketCard(ans.ticket, false));
  };

  // ---------- Operations / Admin ----------
  async function loadAdminOverview(searchUser = '') {
    if (!state.user || state.user.role !== 'ADMIN') return;
    const qs = `?sort=fare${searchUser ? `&searchUser=${encodeURIComponent(searchUser)}` : ''}`;
    const data = await api(`/api/admin/overview${qs}`);
    if (!data.ok) return;

    const kpiBox = $('adminKpis');
    kpiBox.textContent = '';
    const waitingTotal = (data.waitingLists || []).reduce((a, w) => a + w.pnrs.length, 0);
    [
      ['Active trains', fmtNum(state.trains.length)],
      ['Total tickets', fmtNum((data.tickets || []).length)],
      ['Waiting list', fmtNum(waitingTotal)],
      ['Passengers', fmtNum(data.tree ? data.tree.count : 0)]
    ].forEach(([label, val]) => {
      const tile = el('div', 'kpi-tile');
      tile.appendChild(el('span', '', label));
      tile.appendChild(el('strong', '', String(val)));
      kpiBox.appendChild(tile);
    });

    const barsBox = $('mostBookedBars');
    barsBox.textContent = '';
    const maxTotal = Math.max(1, ...(data.mostBooked || []).map((r) => r.total));
    (data.mostBooked || []).forEach((r, idx) => {
      const row = el('div', 'bar-row');
      const head = el('div', 'bar-head');
      head.appendChild(el('strong', '', `${r.name} (#${r.trainId})`));
      head.appendChild(el('span', 'mono-meta', `${fmtNum(r.total)} (${fmtNum(r.confirmed)} confirmed · ${fmtNum(r.waiting)} wait)`));
      row.appendChild(head);
      const track = el('div', 'bar-track');
      const fill = el('div', `bar-fill${idx === 0 ? ' bar-fill-lead' : ''}`);
      fill.style.transform = `scaleX(${Math.max(0.04, r.total / maxTotal).toFixed(3)})`;
      track.appendChild(fill);
      row.appendChild(track);
      barsBox.appendChild(row);
    });

    if (data.tree) {
      $('bstInfoBox').textContent = `Sorted passengers: ${data.tree.inorder.join(', ') || 'none'}`;
    }
    if (data.userSearch) {
      const out = $('bstSearchOut');
      out.hidden = false;
      out.textContent = data.userSearch.found
        ? `Found ${data.userSearch.name} (@${data.userSearch.username}).`
        : `"${data.userSearch.username}" not found.`;
    }

    const paxBody = $('adminPassengersBody');
    paxBody.textContent = '';
    (data.passengers || []).forEach((p) => {
      const tr = el('tr');
      tr.appendChild(el('td', '', p.username));
      tr.appendChild(el('td', '', p.name));
      const td = el('td');
      const btn = el('button', 'btn btn-danger btn-sm', 'Delete');
      btn.type = 'button';
      btn.onclick = async () => {
        const ans = await api('/api/admin/passengers/delete', { username: p.username });
        toast(ans.message, ans.ok ? 'good' : 'error');
        if (ans.ok) loadAdminOverview();
      };
      td.appendChild(btn);
      tr.appendChild(td);
      paxBody.appendChild(tr);
    });

    const qBox = $('adminQueuesBox');
    qBox.textContent = '';
    qBox.appendChild(el('strong', 'admin-index-label', 'Waiting lists'));
    (data.waitingLists || []).forEach((w) => {
      const tag = el('span', 'mono-tag admin-tag', `T${w.trainId}: ${w.pnrs.length ? w.pnrs.join(' → ') : 'empty'}`);
      qBox.appendChild(tag);
    });

    const hBox = $('adminHashBox');
    hBox.textContent = '';
    hBox.appendChild(el('strong', 'admin-index-label', 'Active PNR buckets'));
    if (!data.hashBuckets || data.hashBuckets.length === 0) {
      hBox.appendChild(el('span', 'meta-note', 'Empty'));
    } else {
      data.hashBuckets.forEach((b) => {
        const tag = el('span', 'mono-tag admin-tag', `[${b.bucket}]: ${b.pnrs.join(' → ')}`);
        hBox.appendChild(tag);
      });
    }

    const tBody = $('adminTicketsBody');
    tBody.textContent = '';
    (data.tickets || []).forEach((t) => {
      const tr = el('tr');
      tr.appendChild(el('td', 'cell-mono', String(t.pnr)));
      tr.appendChild(el('td', '', t.passengerName));
      tr.appendChild(el('td', '', t.owner));
      tr.appendChild(el('td', 'cell-mono', `#${t.trainId}`));
      tr.appendChild(el('td', '', `${t.source} → ${t.destination}`));
      tr.appendChild(el('td', '', sentenceLabel(t.travelClass)));
      tr.appendChild(el('td', 'cell-mono', t.seatLabel));
      tr.appendChild(el('td', 'cell-num', `Rs ${fmtNum(t.fare)}`));
      tr.appendChild(el('td', '', sentenceLabel(t.status)));
      const td = el('td');
      const btn = el('button', 'btn btn-danger btn-sm', 'Cancel');
      btn.type = 'button';
      btn.onclick = async () => {
        const ans = await api('/api/tickets/cancel', { pnr: t.pnr });
        toast(ans.message, ans.ok ? 'good' : 'error');
        if (ans.ok) {
          loadTrains();
          loadAdminOverview();
        }
      };
      td.appendChild(btn);
      tr.appendChild(td);
      tBody.appendChild(tr);
    });
  }

  $('adminRefreshBtn').onclick = () => loadAdminOverview();
  $('bstSearchBtn').onclick = () => loadAdminOverview($('bstSearchInput').value.trim());

  $('addTrainForm').onsubmit = async (e) => {
    e.preventDefault();
    const form = new FormData(e.target);
    const ans = await api('/api/admin/trains/add', {
      name: form.get('name'),
      source: form.get('source'),
      destination: form.get('destination'),
      departure: form.get('departure'),
      seats: form.get('seats')
    });
    toast(ans.message, ans.ok ? 'good' : 'error');
    if (ans.ok) {
      e.target.reset();
      await loadTrains();
      loadAdminOverview();
    }
  };

  $('addStationForm').onsubmit = async (e) => {
    e.preventDefault();
    const form = new FormData(e.target);
    const ans = await api('/api/admin/stations/add', { name: form.get('name') });
    toast(ans.message, ans.ok ? 'good' : 'error');
    if (ans.ok) {
      e.target.reset();
      await loadNetwork();
      loadAdminOverview();
    }
  };

  $('saveTrackForm').onsubmit = async (e) => {
    e.preventDefault();
    const form = new FormData(e.target);
    const ans = await api('/api/admin/tracks/save', {
      from: form.get('from'),
      to: form.get('to'),
      km: form.get('km')
    });
    toast(ans.message, ans.ok ? 'good' : 'error');
    if (ans.ok) {
      e.target.reset();
      await loadNetwork();
      await loadTrains();
      loadAdminOverview();
    }
  };

  $('removeStationForm').onsubmit = async (e) => {
    e.preventDefault();
    const form = new FormData(e.target);
    const ans = await api('/api/admin/stations/remove', { name: form.get('name') });
    toast(ans.message, ans.ok ? 'good' : 'error');
    if (ans.ok) {
      await loadNetwork();
      loadAdminOverview();
    }
  };

  // ---------- Boot ----------
  (async function init() {
    initNavigationAndReveals();
    initBookingPanel();
    await Promise.all([loadTrains(), loadNetwork(), loadNextDepartures()]);
    if (state.token) {
      try {
        const me = await api('/api/me');
        if (me.ok) {
          updateAccountUI(me);
        } else {
          state.token = '';
          sessionStorage.removeItem('railToken');
        }
      } catch {
        updateAccountUI(null);
      }
    }
  })();
})();
