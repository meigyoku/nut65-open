// SPDX-License-Identifier: GPL-2.0-or-later
// Translate only built-in copy. Never transform macro text, imports or user input.
const languageKey = "nut65-open.language";
const chinese = (() => {
  if (location.hash === "#zh-CN") return true;
  if (location.hash === "#en") return false;
  try { return localStorage.getItem(languageKey) === "zh-CN"; }
  catch { return false; }
})();
const english = {{en}};
const pageEnglish = {{en-page}};
function tr(text) {
  if (chinese) return text;
  if (!Object.hasOwn(english, text)) throw Error("Missing translation: " + text);
  return english[text];
}
function translateMarkup(root) {
  if (chinese) return;
  function translate(value) {
    const key=value.trim();
    if (!/[\u3400-\u9fff]/.test(key)) return value;
    if (!Object.hasOwn(pageEnglish, key)) throw Error("Missing label: " + key);
    return value.replace(key, () => pageEnglish[key]);
  }
  for (const el of root.querySelectorAll("*")) {
    if (el.matches("script,style") || el.closest('[translate="no"]')) continue;
    for (const a of ["title","aria-label","placeholder"]) {
      if (el.hasAttribute(a)) el.setAttribute(a,translate(el.getAttribute(a)));
    }
    for (const node of el.childNodes)
      if (node.nodeType===Node.TEXT_NODE) node.data=translate(node.data);
  }
}
document.documentElement.lang=chinese ? "zh-CN" : "en";
translateMarkup(document.body);
const languageButton=document.getElementById("language");
languageButton.textContent=chinese ? "English" : "简体中文";
languageButton.lang=chinese ? "en" : "zh-CN";
languageButton.title=chinese ? "切换界面语言" : "Change language";
languageButton.onclick=()=>{
  if (busy) return;
  if ((dirty || linked || macroError || readFailed) && !confirm(chinese
      ? "切换语言会重新加载页面并断开连接，未保存的草稿会丢失。请先导出备份。仍要继续吗？"
      : "Switching languages reloads Studio and disconnects the keyboard. Unsaved edits will be lost. Export a backup first. Continue?")) return;
  const next=chinese ? "en" : "zh-CN";
  try { localStorage.setItem(languageKey,next); } catch { /* file URLs may block storage */ }
  location.hash=next;
  location.reload();
};
