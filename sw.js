"use strict";
const cacheName = "orchard-snake-v3";
const prefix = "orchard-snake-";
const assets = ["./index.html", "./manifest.webmanifest", "./icon-192.png", "./icon-512.png", "./orchard-snake.html"];
const appFiles = new Set(assets.map(path => new URL(path, self.registration.scope).href));
const home = new URL("./index.html", self.registration.scope).href;

self.addEventListener("install", event => {
  event.waitUntil((async () => {
    const cache = await caches.open(cacheName);
    await cache.addAll(assets.map(path => new Request(path, {cache:"reload"})));
    await self.skipWaiting();
  })());
});
self.addEventListener("activate", event => {
  event.waitUntil((async () => {
    const names = await caches.keys();
    await Promise.all(names.filter(name => name.startsWith(prefix) && name !== cacheName)
      .map(name => caches.delete(name)));
    await self.clients.claim();
  })());
});
self.addEventListener("fetch", event => {
  if (event.request.method !== "GET") return;
  const url = new URL(event.request.url);
  if (url.origin !== self.location.origin) return;
  const launch = event.request.mode === "navigate"
    && (url.pathname === new URL(self.registration.scope).pathname
      || url.pathname === new URL(home).pathname);
  if (launch || appFiles.has(url.href)) {
    event.respondWith(caches.open(cacheName).then(async cache =>
      (await cache.match(launch ? home : url.href)) || fetch(event.request)));
  }
});
