(function () {
  var NAV_GROUPS = [
    {
      title: "Overview",
      items: [
        { title: "Welcome & Downloads", path: "index.html" }
      ]
    },
    {
      title: "Tutorials",
      items: [
        { title: "Download, Install & REPL", path: "tutorials/getting-started.html" },
        { title: "Tour of Melody", path: "tutorials/tour-of-melody.html" },
        { title: "Building Apps (Web, UI, Agent)", path: "tutorials/building-apps.html" },
        { title: "Offline Machine Learning", path: "tutorials/machine-learning.html" },
        { title: "Native, Wasm & C Plugins", path: "tutorials/native-and-interop.html" }
      ]
    },
    {
      title: "Language Reference",
      items: [
        { title: "Lexical Rules & Data Types", path: "language/syntax-and-types.html" },
        { title: "Operators & Control Flow", path: "language/operators-and-control-flow.html" },
        { title: "Functions, Classes & Contracts", path: "language/functions-and-oop.html" },
        { title: "Modules, Errors & GC", path: "language/modules-and-errors.html" }
      ]
    },
    {
      title: "C Standard Library",
      items: [
        { title: "Built-ins & Type Methods", path: "stdlib/builtins.html" },
        { title: "math, random, file, json, task", path: "stdlib/core-modules.html" },
        { title: "os, path, time, cli, regex, crypto, url, log, env, uuid", path: "stdlib/system-and-text.html" },
        { title: "net, http, sqlite, ui", path: "stdlib/network-and-data.html" }
      ]
    },
    {
      title: "Melody Libraries (lib/)",
      items: [
        { title: "web, site, orm, data, table, frame", path: "libraries/web-and-data.html" },
        { title: "ml, regression, agent, versions", path: "libraries/ml-and-agents.html" }
      ]
    },
    {
      title: "Compilers & Tooling",
      items: [
        { title: "CLI, Checker, Debugger, Test, Fmt, VS Code", path: "tools/cli-and-devtools.html" },
        { title: "Native Compiler, App Mode, C ABI & Packages", path: "tools/compilers-and-packages.html" }
      ]
    },
    {
      title: "Examples & Benchmarks",
      items: [
        { title: "Examples, Tests & Benchmarks", path: "guides/examples-and-benchmarks.html" }
      ]
    }
  ];

  /* Analog Precision hex badge + clef flowing into compiler chevron */
  var LOGO_SVG =
    '<svg viewBox="0 0 32 32" fill="none" aria-hidden="true">' +
    '  <polygon points="16,2 28,9 28,23 16,30 4,23 4,9" fill="#1C1917" stroke="#D97706" stroke-width="2"/>' +
    '  <path d="M13.2 21.5C10.8 20.5 10.4 17 12.8 14.8C15 12.8 15.8 10.5 14 8.5C12.2 10.6 12.8 15.5 13 23.5" stroke="#F5F5F4" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>' +
    '  <path d="M17.5 11.5L22.5 16L17.5 20.5" stroke="#F59E0B" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"/>' +
    "</svg>";

  var FLAT_PAGES = [];
  NAV_GROUPS.forEach(function (g) {
    g.items.forEach(function (item) {
      FLAT_PAGES.push(item);
    });
  });

  var root = document.body.getAttribute("data-root") || "";
  var currentPage = document.body.getAttribute("data-page") || "index.html";
  var layout = document.body.getAttribute("data-layout") || "docs";

  /* Light / Dark Mode Initialization (Warm Stone / Obsidian Charcoal) */
  var savedTheme = null;
  try {
    localStorage.removeItem("melody-docs-brand");
    savedTheme = localStorage.getItem("melody-docs-theme");
  } catch (e) {}
  if (savedTheme === "dark") {
    document.documentElement.setAttribute("data-theme", "dark");
  }

  var SEARCH_SVG =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<circle cx="11" cy="11" r="7"/><path d="m20 20-3.5-3.5"/></svg>';

  var MENU_SVG =
    '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
    '<line x1="4" y1="7" x2="20" y2="7"/><line x1="4" y1="12" x2="20" y2="12"/><line x1="4" y1="17" x2="20" y2="17"/></svg>';

  var TOP_LINKS = [
    { label: "Overview", path: "index.html", section: "index.html" },
    { label: "Download", path: "index.html#download", section: "download" },
    { label: "Tutorials", path: "tutorials/getting-started.html", section: "tutorials/" },
    { label: "Language", path: "language/syntax-and-types.html", section: "language/" },
    { label: "Stdlib", path: "stdlib/builtins.html", section: "stdlib/" },
    { label: "Examples", path: "guides/examples-and-benchmarks.html", section: "guides/" }
  ];

  function isTopActive(item) {
    if (item.section === "download") return false;
    if (item.section === "index.html") return currentPage === "index.html";
    return currentPage.indexOf(item.section) === 0;
  }

  /* Inject Topbar */
  var header = document.getElementById("topbar");
  if (header) {
    var topNavHtml = TOP_LINKS.map(function (item) {
      var cls = "topnav-link" + (isTopActive(item) ? " active" : "");
      return '<a class="' + cls + '" href="' + root + item.path + '">' + item.label + "</a>";
    }).join("");

    topNavHtml +=
      '<a class="topnav-link" href="https://github.com/ashishvishnuyash/TheMelodyProgrammingLanguage" target="_blank" rel="noopener noreferrer">GitHub</a>';

    header.innerHTML =
      '<div class="topbar-inner">' +
      '  <div class="topbar-left">' +
      '    <button class="menu-btn" id="menu-toggle" type="button" aria-label="Toggle navigation" aria-expanded="false" aria-controls="sidebar">' +
      MENU_SVG + '<span>Menu</span></button>' +
      '    <a class="brand" href="' + root + 'index.html">' +
      LOGO_SVG +
      '      <span>Melody</span>' +
      "    </a>" +
      '    <span class="version-pill">v0.1.0</span>' +
      '    <nav class="topnav" aria-label="Primary navigation">' + topNavHtml + "</nav>" +
      "  </div>" +
      '  <div class="topbar-right">' +
      '    <button class="search-trigger" id="open-search" type="button" aria-label="Search documentation">' +
      SEARCH_SVG +
      '      <span class="search-placeholder">Search docs...</span>' +
      '      <kbd>Ctrl K</kbd>' +
      "    </button>" +
      '    <a class="icon-btn accent" href="' + root + 'index.html#download">Download</a>' +
      '    <button class="icon-btn" id="theme-toggle" type="button" aria-label="Toggle color theme"></button>' +
      "  </div>" +
      "</div>";
  }

  function syncThemeLabel() {
    var btn = document.getElementById("theme-toggle");
    if (!btn) return;
    var dark = document.documentElement.getAttribute("data-theme") === "dark";
    btn.textContent = dark ? "Light" : "Dark";
  }
  syncThemeLabel();

  var themeBtn = document.getElementById("theme-toggle");
  if (themeBtn) {
    themeBtn.addEventListener("click", function () {
      var dark = document.documentElement.getAttribute("data-theme") === "dark";
      var next = dark ? "light" : "dark";
      if (next === "dark") {
        document.documentElement.setAttribute("data-theme", "dark");
      } else {
        document.documentElement.removeAttribute("data-theme");
      }
      try {
        localStorage.setItem("melody-docs-theme", next);
      } catch (e) {}
      syncThemeLabel();
    });
  }

  /* Inject Sidebar (docs layout & mobile drawer on landing page) */
  var sidebar = document.getElementById("sidebar");
  if (!sidebar && layout === "landing") {
    sidebar = document.createElement("aside");
    sidebar.className = "sidebar";
    sidebar.id = "sidebar";
    document.body.appendChild(sidebar);
  }
  var navBackdrop = document.createElement("div");
  navBackdrop.className = "nav-backdrop";
  navBackdrop.setAttribute("aria-hidden", "true");
  document.body.appendChild(navBackdrop);

  if (sidebar) {
    var html =
      '<div class="sidebar-mobile-head">' +
      '  <div class="sidebar-mobile-row">' +
      '    <a class="brand" href="' + root + 'index.html">' + LOGO_SVG + '<span>Melody</span><span class="version-pill" style="display:inline-flex">v0.1.0</span></a>' +
      '    <button class="drawer-close-btn" id="drawer-close" type="button" aria-label="Close navigation">&times;</button>' +
      "  </div>" +
      '  <div class="drawer-quick-links">' +
      '    <a class="btn primary" href="' + root + 'index.html#download">Download v0.1.0</a>' +
      '    <a class="btn" href="https://github.com/ashishvishnuyash/TheMelodyProgrammingLanguage" target="_blank" rel="noopener noreferrer">GitHub</a>' +
      "  </div>" +
      "</div>";
    NAV_GROUPS.forEach(function (group) {
      html += '<div class="nav-group"><div class="nav-group-title">' + group.title + '</div><ul class="nav-list">';
      group.items.forEach(function (item) {
        var active = item.path === currentPage ? " active" : "";
        html += '<li><a class="nav-link' + active + '" href="' + root + item.path + '">' + item.title + "</a></li>";
      });
      html += "</ul></div>";
    });
    sidebar.innerHTML = html;
  }

  var menuBtn = document.getElementById("menu-toggle");
  var drawerCloseBtn = document.getElementById("drawer-close");

  function setDrawerOpen(open) {
    if (!sidebar) return;
    sidebar.classList.toggle("open", open);
    navBackdrop.classList.toggle("open", open);
    document.body.style.overflow = open ? "hidden" : "";
    if (menuBtn) menuBtn.setAttribute("aria-expanded", open ? "true" : "false");
  }

  if (menuBtn && sidebar) {
    menuBtn.addEventListener("click", function () {
      setDrawerOpen(!sidebar.classList.contains("open"));
    });
    if (drawerCloseBtn) {
      drawerCloseBtn.addEventListener("click", function () { setDrawerOpen(false); });
    }
    navBackdrop.addEventListener("click", function () { setDrawerOpen(false); });
    sidebar.querySelectorAll("a").forEach(function (a) {
      a.addEventListener("click", function () { setDrawerOpen(false); });
    });
  }

  /* Inject Prev / Next Pager */
  var pagerEl = document.getElementById("pager");
  if (pagerEl) {
    var idx = -1;
    for (var i = 0; i < FLAT_PAGES.length; i++) {
      if (FLAT_PAGES[i].path === currentPage) {
        idx = i;
        break;
      }
    }
    var pagerHtml = "";
    if (idx > 0) {
      var prev = FLAT_PAGES[idx - 1];
      pagerHtml +=
        '<a class="pager-link prev" href="' + root + prev.path + '">' +
        '<span class="pager-label">Previous</span>' +
        '<span class="pager-title">' + prev.title + "</span></a>";
    }
    if (idx >= 0 && idx + 1 < FLAT_PAGES.length) {
      var next = FLAT_PAGES[idx + 1];
      pagerHtml +=
        '<a class="pager-link next" href="' + root + next.path + '">' +
        '<span class="pager-label">Next</span>' +
        '<span class="pager-title">' + next.title + "</span></a>";
    }
    pagerEl.innerHTML = pagerHtml;
  }

  /* Build Right TOC */
  var tocList = document.getElementById("toc-list");
  var mainContent = document.querySelector(".content");
  if (tocList && mainContent) {
    var headings = mainContent.querySelectorAll("h2[id], h3[id]");
    var tocHtml = "";
    headings.forEach(function (h) {
      var sub = h.tagName === "H3" ? " sub" : "";
      tocHtml += '<li><a class="' + sub.trim() + '" href="#' + h.id + '">' + h.textContent + "</a></li>";
    });
    tocList.innerHTML = tocHtml;
    var tocLinks = Array.prototype.slice.call(tocList.querySelectorAll("a"));

    if (headings.length >= 3) {
      var mToc = document.createElement("details");
      mToc.className = "mobile-toc";
      mToc.innerHTML =
        "<summary>On this page (" + headings.length + " sections)</summary>" +
        '<ul class="mobile-toc-list">' + tocHtml + "</ul>";
      var anchorAfter = mainContent.querySelector(".lead") || mainContent.querySelector("h1");
      if (anchorAfter && anchorAfter.parentNode === mainContent) {
        anchorAfter.insertAdjacentElement("afterend", mToc);
      } else {
        mainContent.insertBefore(mToc, mainContent.firstChild);
      }
      mToc.querySelectorAll("a").forEach(function (a) {
        a.addEventListener("click", function () { mToc.open = false; });
      });
    }

    if (tocLinks.length > 0 && "IntersectionObserver" in window) {
      var observer = new IntersectionObserver(
        function (entries) {
          entries.forEach(function (entry) {
            if (entry.isIntersecting) {
              var id = entry.target.id;
              tocLinks.forEach(function (a) {
                a.classList.toggle("active", a.getAttribute("href") === "#" + id);
              });
            }
          });
        },
        { rootMargin: "-70px 0px -75% 0px" }
      );
      headings.forEach(function (h) {
        observer.observe(h);
      });
    }
  }

  /* Copy utility */
  function copyTextWithFeedback(text, btn, idleText) {
    function done() {
      btn.textContent = "Copied";
      setTimeout(function () { btn.textContent = idleText; }, 1400);
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, function () { fallbackCopy(); });
    } else {
      fallbackCopy();
    }
    function fallbackCopy() {
      var ta = document.createElement("textarea");
      ta.value = text;
      document.body.appendChild(ta);
      ta.select();
      try { document.execCommand("copy"); } catch (e) {}
      document.body.removeChild(ta);
      done();
    }
  }

  /* Melody Syntax Highlighter */
  function escHtml(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  var MELODY_KW = new Set([
    "if", "elif", "else", "while", "for", "in", "break", "continue",
    "return", "fn", "import", "del", "and", "or", "not", "try", "catch",
    "throw", "class", "extends", "super", "let", "enum", "interface", "match", "case"
  ]);
  var MELODY_CONST = new Set(["true", "false", "null"]);
  var MELODY_TYPES = new Set(["int", "float", "string", "bool", "list", "dict", "bytes", "function"]);

  function highlightMelody(src) {
    var out = "";
    var i = 0;
    var n = src.length;
    while (i < n) {
      var c = src[i];
      if (c === "#") {
        var j = i;
        while (j < n && src[j] !== "\n") j++;
        out += '<span class="tok-com">' + escHtml(src.slice(i, j)) + "</span>";
        i = j;
      } else if (c === "/" && src[i + 1] === "*") {
        var end = src.indexOf("*/", i + 2);
        var stop = end === -1 ? n : end + 2;
        out += '<span class="tok-com">' + escHtml(src.slice(i, stop)) + "</span>";
        i = stop;
      } else if (c === '"' || c === "'") {
        var q = c;
        var k = i + 1;
        while (k < n) {
          if (src[k] === "\\" && k + 1 < n) {
            k += 2;
          } else if (src[k] === q) {
            k++;
            break;
          } else {
            k++;
          }
        }
        out += '<span class="tok-str">' + escHtml(src.slice(i, k)) + "</span>";
        i = k;
      } else if (/[0-9]/.test(c)) {
        var m = src.slice(i).match(/^\d+(?:\.\d+)?(?:[eE][+-]?\d+)?/);
        out += '<span class="tok-num">' + escHtml(m[0]) + "</span>";
        i += m[0].length;
      } else if (/[A-Za-z_]/.test(c)) {
        var idm = src.slice(i).match(/^[A-Za-z_]\w*/);
        var word = idm[0];
        var nextChar = src[i + word.length];
        if (MELODY_KW.has(word)) {
          out += '<span class="tok-kw">' + word + "</span>";
        } else if (MELODY_CONST.has(word)) {
          out += '<span class="tok-const">' + word + "</span>";
        } else if (MELODY_TYPES.has(word)) {
          out += '<span class="tok-type">' + word + "</span>";
        } else if (nextChar === "(") {
          out += '<span class="tok-fn">' + word + "</span>";
        } else {
          out += escHtml(word);
        }
        i += word.length;
      } else {
        out += escHtml(c);
        i++;
      }
    }
    return out;
  }

  /* Enhance code blocks with headers, copy buttons & Melody highlighting */
  document.querySelectorAll("pre > code").forEach(function (codeEl) {
    var pre = codeEl.parentElement;
    var raw = codeEl.textContent.replace(/^\n+|\n+$/g, "");
    var lang = "text";
    if (codeEl.className) {
      var match = codeEl.className.match(/language-([a-z0-9_-]+)/i);
      if (match) lang = match[1].toLowerCase();
    }

    if (lang === "melody") {
      codeEl.innerHTML = highlightMelody(raw);
    } else {
      codeEl.textContent = raw;
    }

    if (!pre.parentElement.classList.contains("code-wrap")) {
      var wrap = document.createElement("div");
      wrap.className = "code-wrap";
      var head = document.createElement("div");
      head.className = "code-head";
      var label = document.createElement("span");
      label.className = "code-label";
      label.textContent = lang;
      var btn = document.createElement("button");
      btn.type = "button";
      btn.className = "copy-btn";
      btn.textContent = "Copy";
      btn.addEventListener("click", function () {
        copyTextWithFeedback(raw, btn, "Copy");
      });
      head.appendChild(label);
      head.appendChild(btn);
      pre.parentNode.insertBefore(wrap, pre);
      wrap.appendChild(head);
      wrap.appendChild(pre);
    }
  });

  /* Inline copy buttons */
  document.querySelectorAll("[data-copy]").forEach(function (btn) {
    btn.addEventListener("click", function () {
      copyTextWithFeedback(btn.getAttribute("data-copy") || "", btn, "Copy");
    });
  });

  /* Platform / example tabs */
  document.querySelectorAll(".tabs").forEach(function (group) {
    var btns = group.querySelectorAll(".tab-btn");
    var panels = group.querySelectorAll(".tab-panel");
    btns.forEach(function (btn, index) {
      btn.addEventListener("click", function () {
        btns.forEach(function (b) { b.classList.remove("active"); });
        panels.forEach(function (p) { p.classList.remove("active"); });
        btn.classList.add("active");
        if (panels[index]) panels[index].classList.add("active");
      });
    });
  });

  /* Search Modal */
  var modalBackdrop = document.createElement("div");
  modalBackdrop.className = "search-backdrop";
  modalBackdrop.innerHTML =
    '<div class="search-modal" role="dialog" aria-modal="true" aria-label="Search Melody documentation">' +
    '  <div class="search-input-row">' +
    SEARCH_SVG +
    '    <input id="search-box" type="text" placeholder="Search functions, modules, syntax, CLI flags, downloads..." autocomplete="off">' +
    '    <button class="copy-btn" id="close-search" type="button">Esc</button>' +
    "  </div>" +
    '  <div class="search-results" id="search-results"></div>' +
    "</div>";
  document.body.appendChild(modalBackdrop);

  var searchBox = document.getElementById("search-box");
  var searchResults = document.getElementById("search-results");
  var selectedIdx = 0;

  function renderResults(query) {
    var items = window.MELODY_SEARCH_INDEX || [];
    var q = (query || "").trim().toLowerCase();
    var matches = [];
    if (!q) {
      matches = items.slice(0, 12);
    } else {
      var tokens = q.split(/\s+/);
      items.forEach(function (item) {
        var hay = (item.title + " " + item.category + " " + item.keywords + " " + item.summary).toLowerCase();
        var ok = tokens.every(function (t) { return hay.indexOf(t) !== -1; });
        if (ok) {
          var score = item.title.toLowerCase().indexOf(q) === 0 ? 3 : item.title.toLowerCase().indexOf(q) !== -1 ? 2 : 1;
          matches.push({ item: item, score: score });
        }
      });
      matches.sort(function (a, b) { return b.score - a.score; });
      matches = matches.slice(0, 20).map(function (m) { return m.item; });
    }

    selectedIdx = 0;
    if (matches.length === 0) {
      searchResults.innerHTML = '<div class="search-empty">No matching documentation entries found.</div>';
      return;
    }

    searchResults.innerHTML = matches
      .map(function (item, idx) {
        return (
          '<a class="search-item' + (idx === 0 ? " selected" : "") + '" href="' + root + item.url + '">' +
          '  <div class="search-item-head">' +
          '    <span class="search-item-title">' + escHtml(item.title) + "</span>" +
          '    <span class="search-item-cat">' + escHtml(item.category) + "</span>" +
          "  </div>" +
          '  <div class="search-item-desc">' + escHtml(item.summary) + "</div>" +
          "</a>"
        );
      })
      .join("");
  }

  function openSearch() {
    modalBackdrop.classList.add("open");
    renderResults(searchBox.value);
    setTimeout(function () { searchBox.focus(); }, 20);
  }

  function closeSearch() {
    modalBackdrop.classList.remove("open");
  }

  var openSearchBtn = document.getElementById("open-search");
  var closeSearchBtn = document.getElementById("close-search");
  if (openSearchBtn) openSearchBtn.addEventListener("click", openSearch);
  if (closeSearchBtn) closeSearchBtn.addEventListener("click", closeSearch);
  modalBackdrop.addEventListener("click", function (e) {
    if (e.target === modalBackdrop) closeSearch();
  });

  if (searchBox) {
    searchBox.addEventListener("input", function () {
      renderResults(searchBox.value);
    });
    searchBox.addEventListener("keydown", function (e) {
      var links = searchResults.querySelectorAll(".search-item");
      if (!links.length) return;
      if (e.key === "ArrowDown") {
        e.preventDefault();
        selectedIdx = (selectedIdx + 1) % links.length;
      } else if (e.key === "ArrowUp") {
        e.preventDefault();
        selectedIdx = (selectedIdx - 1 + links.length) % links.length;
      } else if (e.key === "Enter") {
        e.preventDefault();
        if (links[selectedIdx]) window.location.href = links[selectedIdx].getAttribute("href");
        return;
      }
      links.forEach(function (el, i) {
        el.classList.toggle("selected", i === selectedIdx);
      });
      if (links[selectedIdx]) {
        links[selectedIdx].scrollIntoView({ block: "nearest" });
      }
    });
  }

  document.addEventListener("keydown", function (e) {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
      e.preventDefault();
      if (modalBackdrop.classList.contains("open")) closeSearch();
      else openSearch();
    } else if (e.key === "/" && !modalBackdrop.classList.contains("open") &&
               !/^(INPUT|TEXTAREA)$/.test(document.activeElement.tagName)) {
      e.preventDefault();
      openSearch();
    } else if (e.key === "Escape") {
      if (modalBackdrop.classList.contains("open")) closeSearch();
      else if (sidebar && sidebar.classList.contains("open")) setDrawerOpen(false);
    }
  });
})();
