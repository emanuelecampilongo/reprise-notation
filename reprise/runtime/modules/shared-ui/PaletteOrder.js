// SPDX-License-Identifier: GPL-3.0-only
// Persist only semantic IDs; catalog definition always wins over stale or unknown IDs.
function mergeOrder(entries, stored, keyFor) {
    const byId = new Map()
    for (const entry of entries) {
        const id = keyFor(entry)
        if (typeof id === "string" && id.length > 0 && !byId.has(id)) byId.set(id, entry)
    }
    const result = []
    // QML receives a QVariantList as a Qt sequence, not always as a JS Array.
    const order = stored && typeof stored === "object" && Number.isInteger(stored.length)
                  && stored.length >= 0 && stored.length <= 256 ? stored : []
    for (let i = 0; i < Math.min(order.length, 256); ++i) {
        const id = order[i]
        if (byId.has(id)) {
            result.push(byId.get(id))
            byId.delete(id)
        }
    }
    for (const entry of byId.values()) result.push(entry)
    return result
}

// Destination is a live cell in the same grid, never an action/button or another group.
function moveOrder(entries, source, destination, keyFor) {
    const order = mergeOrder(entries, [], keyFor).map(keyFor)
    const from = order.indexOf(source)
    const to = order.indexOf(destination)
    if (from < 0 || to < 0 || from === to) return null
    order.splice(from, 1)
    order.splice(to, 0, source)
    return order
}

// Preview positions are independent of settings/model mutations.
function previewIndex(index, origin, destination, insert) {
    if (destination < 0) return index
    if (insert) return index >= destination ? index + 1 : index
    if (origin < 0 || origin === destination || index === origin) return index
    if (origin < destination && index > origin && index <= destination) return index - 1
    if (origin > destination && index < origin && index >= destination) return index + 1
    return index
}

// Locate an untransformed (layout) slot, including cells moving on screen.
function slotAt(grid, cells, point) {
    if (!grid || !cells) return ""
    const pos = grid.mapFromGlobal(point)
    for (let i = 0; i < cells.count; ++i) {
        const cell = cells.itemAt(i)
        if (cell && cell.visible && cell.contains(Qt.point(pos.x - cell.x, pos.y - cell.y))) return cell.orderKey
    }
    return ""
}

function insertBefore(items, moving, before) {
    const index = items.indexOf(before)
    return index < 0 ? items.concat(moving)
                     : items.slice(0, index).concat(moving, items.slice(index))
}

// A batch transfer consumes only IDs present in one live grid, preserving its order.
function transferPlacement(entries, count, overrides, orders, prefix, requested, toPrimary, keyFor, before) {
    if (!Array.isArray(requested) || requested.length === 0 || requested.length > 256) return null
    const placement = splitPlacement(entries, count, overrides, keyFor)
    const source = prefix + (toPrimary ? ":more" : ":primary")
    const target = prefix + (toPrimary ? ":primary" : ":more")
    const from = mergeOrder(toPrimary ? placement.extra : placement.primary, orders?.[source], keyFor).map(keyFor)
    const to = mergeOrder(toPrimary ? placement.primary : placement.extra, orders?.[target], keyFor).map(keyFor)
    const moving = from.filter(id => requested.includes(id))
    if (moving.length === 0) return null
    const next = Object.assign({}, overrides || ({}))
    entries.forEach((entry, index) => {
        const id = keyFor(entry)
        if (!moving.includes(id)) return
        if ((index < count) === toPrimary) delete next[id]
        else next[id] = toPrimary
    })
    return { overrides: next, orders: Object.assign({}, orders || ({}), {
        [source]: from.filter(id => !moving.includes(id)), [target]: insertBefore(to, moving, before)
    }) }
}

// The stored overrides change grid membership, never the available catalog.
function splitPlacement(entries, count, overrides, keyFor) {
    const primary = []
    const extra = []
    entries.forEach((entry, index) => {
        const preference = overrides?.[keyFor(entry)]
        const inPrimary = typeof preference === "boolean" ? preference : index < count
        if (inPrimary) primary.push(entry)
        else extra.push(entry)
    })
    return {primary, extra}
}
