(function () {
  var NAV_GROUPS = [
    {
      title: "Overview",
      items: [
        { title: "Welcome to Melody", path: "index.html" }
      ]
    },
    {
      title: "Tutorials",
      items: [
        { title: "Getting Started & REPL", path: "tutorials/getting-started.html" },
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

  var FLAT_PAGES = [];
  NAV_GROUPS.forEach(function (g) {
    g.items.forEach(function (item) {
      FLAT_PAGES.push(item);
    });
  });

  var root = document.body.getAttribute("data-root") || "";
  var currentPage = document.body.getAttribute("data-page") || "index.html";

  /* Theme initialization */
  var savedTheme = null;
  try {
    savedTheme = localStorage.getItem("melody-docs-theme");
  } catch (e) {}
  if (savedTheme === "dark") {
    document.documentElement.setAttribute("data-theme", "dark");
  }

  /* Inject Topbar */
  var header = document.getElementById("topbar");
  if (header) {
    header.innerHTML =
      '<div class="topbar-left">' +
      '  <button class="menu-btn" id="menu-toggle" type="button" aria-label="Toggle navigation">Menu</button>' +
      '  <a class="brand" href="' + root + 'index.html">' +
      '    <svg viewBox="0 0 32 32" fill="none" stroke="currentColor" stroke-width="3.4" stroke-linecap="round" aria-hidden="true">' +
      '      <path d="M4 14v6m8-15v22m8-17v14m8-11v5"/>' +
      '    </svg>' +
      '    <span>Melody</span>' +
      '  </a>' +
      '  <span class="version-pill">v0.1.0</span>' +
      '</div>' +
      '<div class="topbar-right">' +
      '  <button class="search-trigger" id="open-search" type="button">' +
      '    <span>&#128269;</span>' +
      '    <span class="search-placeholder">Search docs...</span>' +
      '    <kbd>Ctrl K</kbd>' +
      '  </button>' +
      '  <button class="icon-btn" id="theme-toggle" type="button" aria-label="Toggle color theme"></button>' +
      '</div>';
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

  /* Inject Sidebar */
  var sidebar = document.getElementById("sidebar");
  if (sidebar) {
    var html = "";
    NAV_GROUPS.forEach(function (group) {
      html += '<div class="nav-group"><div class="nav-group-title">' + group.title + '</div><ul class="nav-list">';
      group.items.forEach(function (item) {
        var active = item.path === currentPage ? " active" : "";
        html += '<li><a class="nav-link' + active + '" href="' + root + item.path + '">' + item.title + '</a></li>';
      });
      html += '</ul></div>';
    });
    sidebar.innerHTML = html;
  }

  var menuBtn = document.getElementById("menu-toggle");
  if (menuBtn && sidebar) {
    menuBtn.addEventListener("click", function () {
      sidebar.classList.toggle("open");
    });
    document.addEventListener("click", function (e) {
      if (sidebar.classList.contains("open") && !sidebar.contains(e.target) && e.target !== menuBtn) {
        sidebar.classList.remove("open");
      }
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
        '<span class="pager-title">' + prev.title + '</span></a>';
    }
    if (idx >= 0 && idx + 1 < FLAT_PAGES.length) {
      var next = FLAT_PAGES[idx + 1];
      pagerHtml +=
        '<a class="pager-link next" href="' + root + next.path + '">' +
        '<span class="pager-label">Next</span>' +
        '<span class="pager-title">' + next.title + '</span></a>';
    }
    pagerEl.innerHTML = pagerHtml;
  }

  /* Build Right TOC */
  var tocList = document.getElementById("toc-list");
  var mainContent = document.querySelector(".content");
  if (tocList && mainContent) {
    var headings = mainContent.querySelectorAll("h2[id], h3[id]");
    var tocHtml = "";
    var tocLinks = [];
    headings.forEach(function (h) {
      var sub = h.tagName === "H3" ? " sub" : "";
      tocHtml += '<li><a class="' + sub.trim() + '" href="#' + h.id + '">' + h.textContent + '</a></li>';
    });
    tocList.innerHTML = tocHtml;
    tocLinks = Array.prototype.slice.call(tocList.querySelectorAll("a"));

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

  /* Melody Syntax Highlighter (pure single-pass tokenizer -> escaped HTML) */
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
        if (navigator.clipboard && navigator.clipboard.writeText) {
          navigator.clipboard.writeText(raw).then(function () {
            btn.textContent = "Copied";
            setTimeout(function () { btn.textContent = "Copy"; }, 1400);
          });
        } else {
          var ta = document.createElement("textarea");
          ta.value = raw;
          document.body.appendChild(ta);
          ta.select();
          try { document.execCommand("copy"); } catch (e) {}
          document.body.removeChild(ta);
          btn.textContent = "Copied";
          setTimeout(function () { btn.textContent = "Copy"; }, 1400);
        }
      });
      head.appendChild(label);
      head.appendChild(btn);
      pre.parentNode.insertBefore(wrap, pre);
      wrap.appendChild(head);
      wrap.appendChild(pre);
    }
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
    '    <span>&#128269;</span>' +
    '    <input id="search-box" type="text" placeholder="Search functions, modules, syntax, CLI flags..." autocomplete="off">' +
    '    <button class="copy-btn" id="close-search" type="button">Esc</button>' +
    '  </div>' +
    '  <div class="search-results" id="search-results"></div>' +
    '</div>';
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
          '    <span class="search-item-title">' + escHtml(item.title) + '</span>' +
          '    <span class="search-item-cat">' + escHtml(item.category) + '</span>' +
          '  </div>' +
          '  <div class="search-item-desc">' + escHtml(item.summary) + '</div>' +
          '</a>'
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
    } else if (e.key === "Escape" && modalBackdrop.classList.contains("open")) {
      closeSearch();
    }
  });
})();
