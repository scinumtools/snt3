(() => {
  "use strict";

  const STORAGE_KEY = "snt-code-tabs-language";

  function tabLanguage(tab) {
    const prefix = "snt-code-tab-language-";
    const match = [...tab.classList].find((name) => name.startsWith(prefix));
    return match ? match.slice(prefix.length) : "";
  }

  function initialise(group) {
    const tabs = [...group.querySelectorAll(":scope > .snt-code-tab")];
    if (tabs.length < 2) {
      return;
    }

    const nav = document.createElement("div");
    nav.className = "snt-code-tabs-nav";
    nav.setAttribute("role", "tablist");
    nav.setAttribute("aria-label", "Code examples by language and interface");

    let preferred = "";
    try {
      preferred = window.localStorage.getItem(STORAGE_KEY) || "";
    } catch (error) {
      preferred = "";
    }

    let active = tabs.findIndex((tab) => tabLanguage(tab) === preferred);
    if (active < 0) {
      active = 0;
    }

    const buttons = tabs.map((tab, index) => {
      const title = tab.querySelector(":scope > .snt-code-tab-title");
      const label = title ? title.textContent.trim() : `Example ${index + 1}`;
      const panelId = `${group.id}-panel-${index}`;
      const tabId = `${group.id}-tab-${index}`;

      tab.id = panelId;
      tab.setAttribute("role", "tabpanel");
      tab.setAttribute("aria-labelledby", tabId);
      tab.setAttribute("tabindex", "0");

      const button = document.createElement("button");
      button.type = "button";
      button.id = tabId;
      button.className = "snt-code-tabs-button";
      button.textContent = label;
      button.setAttribute("role", "tab");
      button.setAttribute("aria-controls", panelId);
      button.setAttribute("aria-selected", "false");
      button.tabIndex = -1;
      button.addEventListener("click", () => select(index, true));
      nav.appendChild(button);
      return button;
    });

    function select(index, focus) {
      active = index;
      tabs.forEach((tab, tabIndex) => {
        const selected = tabIndex === active;
        tab.classList.toggle("is-active", selected);
        buttons[tabIndex].setAttribute("aria-selected", String(selected));
        buttons[tabIndex].tabIndex = selected ? 0 : -1;
      });
      if (focus) {
        buttons[active].focus();
      }

      const language = tabLanguage(tabs[active]);
      if (language) {
        try {
          window.localStorage.setItem(STORAGE_KEY, language);
        } catch (error) {
          // Storage can be unavailable in private or restricted browser contexts.
        }
      }
    }

    nav.addEventListener("keydown", (event) => {
      let next = active;
      if (event.key === "ArrowLeft") {
        next = (active - 1 + tabs.length) % tabs.length;
      } else if (event.key === "ArrowRight") {
        next = (active + 1) % tabs.length;
      } else if (event.key === "Home") {
        next = 0;
      } else if (event.key === "End") {
        next = tabs.length - 1;
      } else {
        return;
      }
      event.preventDefault();
      select(next, true);
    });

    group.insertBefore(nav, tabs[0]);
    group.classList.add("snt-code-tabs-ready");
    select(active, false);
  }

  function initialiseAll() {
    document.querySelectorAll(".snt-code-tabs").forEach(initialise);
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", initialiseAll, { once: true });
  } else {
    initialiseAll();
  }
})();
