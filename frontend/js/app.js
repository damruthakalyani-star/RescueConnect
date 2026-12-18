const API_BASE = "http://localhost:8080/api";

let currentPage = "dashboard";
let historyOrder = "newest";

/* ---------------- UTILITIES ---------------- */
function showToast(msg, isError = false) {
    const toast = document.getElementById("toast");
    toast.textContent = msg;
    toast.className = isError ? "toast error" : "toast";
    setTimeout(() => {
        toast.classList.add("hidden");
    }, 3000);
}

function escapeHtml(str) {
    if (str === null || str === undefined) return "";
    return String(str)
        .replace(/&/g, "&amp;")
        .replace(/</g, "&lt;")
        .replace(/>/g, "&gt;")
        .replace(/"/g, "&quot;");
}

async function apiFetch(endpoint, options = {}) {
    const statusEl = document.getElementById("serverStatus");
    const statusText = document.getElementById("serverStatusText");
    try {
        const res = await fetch(`${API_BASE}${endpoint}`, {
            cache: "no-store",
            headers: { "Content-Type": "application/json" },
            ...options
        });
        statusEl.className = "server-status online";
        statusText.textContent = "C Backend Online";
        const data = await res.json();
        if (!res.ok) {
            throw new Error(data.error || "Request failed");
        }
        return data;
    } catch (err) {
        if (err.message === "Failed to fetch") {
            statusEl.className = "server-status offline";
            statusText.textContent = "C Backend Offline";
        }
        throw err;
    }
}

/* ---------------- NAVIGATION ---------------- */
const pageTitles = {
    dashboard: "Dashboard",
    resources: "Resource Management",
    requests: "Emergency Requests",
    volunteers: "Volunteer Management",
    history: "Activity History"
};

function switchPage(page, updateHash = true) {
    if (!pageTitles[page]) page = "dashboard";
    currentPage = page;
    if (updateHash && window.location.hash !== `#${page}`) {
        window.location.hash = page;
    }
    document.querySelectorAll(".nav-item").forEach(btn => {
        btn.classList.toggle("active", btn.dataset.page === page);
    });
    document.querySelectorAll(".page").forEach(sec => {
        sec.classList.toggle("active", sec.id === `page-${page}`);
    });
    document.getElementById("pageTitle").textContent = pageTitles[page] || "RescueConnect";
    document.getElementById("sidebar").classList.remove("open");
    loadCurrentPage();
}

function loadCurrentPage() {
    if (currentPage === "dashboard") return loadDashboard();
    if (currentPage === "resources") return loadResources();
    if (currentPage === "requests") return loadRequests();
    if (currentPage === "volunteers") return loadVolunteers();
    if (currentPage === "history") return loadHistory();
}

/* ---------------- 1. DASHBOARD ---------------- */
async function loadDashboard() {
    try {
        const data = await apiFetch("/dashboard");
        document.getElementById("statResources").textContent = data.total_resources ?? 0;
        document.getElementById("statTotalRequests").textContent = data.total_requests ?? 0;
        document.getElementById("statPending").textContent = data.pending_requests ?? 0;
        document.getElementById("statCritical").textContent = data.critical_requests ?? 0;
        document.getElementById("statVolunteers").textContent = data.available_volunteers ?? 0;
        document.getElementById("statCompleted").textContent = data.completed_requests ?? 0;

        const reqBody = document.getElementById("dashRequestsBody");
        if (!data.recent_requests || data.recent_requests.length === 0) {
            reqBody.innerHTML = `<tr><td colspan="5">No emergency requests yet.</td></tr>`;
        } else {
            reqBody.innerHTML = data.recent_requests.map(r => `
                <tr class="${r.priority === 'Critical' ? 'row-critical' : ''}">
                    <td>#${r.id}</td>
                    <td>${escapeHtml(r.person_name)}</td>
                    <td>${escapeHtml(r.required_resource)} (${r.quantity})</td>
                    <td><span class="badge badge-${r.priority.toLowerCase()}">${escapeHtml(r.priority)}</span></td>
                    <td>${escapeHtml(r.status)}</td>
                </tr>
            `).join("");
        }

        const actList = document.getElementById("dashActivitiesList");
        if (!data.recent_activities || data.recent_activities.length === 0) {
            actList.innerHTML = `<li>No recent activities.</li>`;
        } else {
            actList.innerHTML = data.recent_activities.map(a => `
                <li>
                    <strong>[${escapeHtml(a.module)}]</strong> ${escapeHtml(a.description)}
                    <small>${escapeHtml(a.datetime)}</small>
                </li>
            `).join("");
        }
    } catch (err) {
        showToast("Cannot connect to C backend on port 8080", true);
    }
}

/* ---------------- 2. RESOURCES (Singly Linked List) ---------------- */
async function loadResources() {
    const search = document.getElementById("resSearch").value.trim();
    try {
        const list = await apiFetch(`/resources?search=${encodeURIComponent(search)}`);
        const tbody = document.getElementById("resourcesBody");
        if (list.length === 0) {
            tbody.innerHTML = `<tr><td colspan="6">No resources found.</td></tr>`;
            return;
        }
        tbody.innerHTML = list.map(r => `
            <tr>
                <td>#${r.id}</td>
                <td><strong>${escapeHtml(r.name)}</strong></td>
                <td>${escapeHtml(r.category)}</td>
                <td><span class="badge badge-green">${r.quantity}</span></td>
                <td>${escapeHtml(r.location)}</td>
                <td>
                    <button class="btn btn-outline btn-sm" onclick="editResource(${r.id}, '${escapeHtml(r.name)}', '${escapeHtml(r.category)}', ${r.quantity}, '${escapeHtml(r.location)}')">Edit</button>
                    <button class="btn btn-outline btn-sm" onclick="quickQty(${r.id}, ${r.quantity})">± Qty</button>
                    <button class="btn btn-danger btn-sm" onclick="deleteResource(${r.id})">Delete</button>
                </td>
            </tr>
        `).join("");
    } catch (err) {
        showToast(err.message, true);
    }
}

function editResource(id, name, category, quantity, location) {
    document.getElementById("resEditId").value = id;
    document.getElementById("resName").value = name;
    document.getElementById("resCategory").value = category;
    document.getElementById("resQuantity").value = quantity;
    document.getElementById("resLocation").value = location;
    document.getElementById("resFormTitle").textContent = `Update Resource #${id}`;
    document.getElementById("resSubmitBtn").textContent = "Update Resource";
    document.getElementById("resCancelBtn").classList.remove("hidden");
}

function resetResourceForm() {
    document.getElementById("resourceForm").reset();
    document.getElementById("resEditId").value = "";
    document.getElementById("resFormTitle").textContent = "Add New Resource";
    document.getElementById("resSubmitBtn").textContent = "Add Resource";
    document.getElementById("resCancelBtn").classList.add("hidden");
}

async function quickQty(id, currentQty) {
    const val = prompt(`Enter new quantity for Resource #${id}:`, currentQty);
    if (val === null) return;
    const qty = parseInt(val, 10);
    if (isNaN(qty) || qty < 0) {
        showToast("Invalid quantity", true);
        return;
    }
    try {
        await apiFetch(`/resources/${id}`, {
            method: "PUT",
            body: JSON.stringify({ quantity: qty })
        });
        showToast("Quantity updated");
        loadResources();
    } catch (err) {
        showToast(err.message, true);
    }
}

async function deleteResource(id) {
    if (!confirm(`Delete resource #${id}?`)) return;
    try {
        await apiFetch(`/resources/${id}`, { method: "DELETE" });
        showToast("Resource deleted");
        loadResources();
    } catch (err) {
        showToast(err.message, true);
    }
}

/* ---------------- 3. EMERGENCY REQUESTS (Priority Queue) ---------------- */
async function loadRequests() {
    const search = document.getElementById("reqSearch").value.trim();
    try {
        const list = await apiFetch(`/requests?search=${encodeURIComponent(search)}`);
        const tbody = document.getElementById("requestsBody");
        if (list.length === 0) {
            tbody.innerHTML = `<tr><td colspan="10">No emergency requests found.</td></tr>`;
            return;
        }
        tbody.innerHTML = list.map(r => `
            <tr class="${r.priority === 'Critical' ? 'row-critical' : ''}">
                <td>#${r.id}</td>
                <td><strong>${escapeHtml(r.person_name)}</strong></td>
                <td>${escapeHtml(r.required_resource)}</td>
                <td>${r.quantity}</td>
                <td>${escapeHtml(r.location)}</td>
                <td>${escapeHtml(r.contact)}</td>
                <td><span class="badge badge-${r.priority.toLowerCase()}">${escapeHtml(r.priority)}</span></td>
                <td>
                    <select onchange="updateRequestStatus(${r.id}, this.value)">
                        <option value="Pending" ${r.status === 'Pending' ? 'selected' : ''}>Pending</option>
                        <option value="In Progress" ${r.status === 'In Progress' ? 'selected' : ''}>In Progress</option>
                        <option value="Completed" ${r.status === 'Completed' ? 'selected' : ''}>Completed</option>
                    </select>
                </td>
                <td>${escapeHtml(r.datetime)}</td>
                <td>
                    <button class="btn btn-danger btn-sm" onclick="deleteRequest(${r.id})">Delete</button>
                </td>
            </tr>
        `).join("");
    } catch (err) {
        showToast(err.message, true);
    }
}

async function updateRequestStatus(id, status) {
    try {
        await apiFetch(`/requests/${id}`, {
            method: "PUT",
            body: JSON.stringify({ status })
        });
        showToast(`Request #${id} marked ${status}`);
        loadRequests();
    } catch (err) {
        showToast(err.message, true);
    }
}

async function deleteRequest(id) {
    if (!confirm(`Delete request #${id}?`)) return;
    try {
        await apiFetch(`/requests/${id}`, { method: "DELETE" });
        showToast("Request deleted");
        loadRequests();
    } catch (err) {
        showToast(err.message, true);
    }
}

/* ---------------- 4. VOLUNTEERS (Circular Linked List) ---------------- */
async function loadVolunteers() {
    const search = document.getElementById("volSearch").value.trim();
    try {
        const list = await apiFetch(`/volunteers?search=${encodeURIComponent(search)}`);
        const tbody = document.getElementById("volunteersBody");
        if (list.length === 0) {
            tbody.innerHTML = `<tr><td colspan="7">No volunteers found.</td></tr>`;
            return;
        }
        tbody.innerHTML = list.map(v => `
            <tr>
                <td>#${v.id}</td>
                <td><strong>${escapeHtml(v.name)}</strong></td>
                <td>${escapeHtml(v.phone)}</td>
                <td>${escapeHtml(v.skills)}</td>
                <td>${escapeHtml(v.location)}</td>
                <td>
                    <span class="badge ${v.available ? 'badge-green' : 'badge-red'}">
                        ${v.available ? 'Available' : 'Unavailable'}
                    </span>
                </td>
                <td>
                    <button class="btn btn-outline btn-sm" onclick="editVolunteer(${v.id}, '${escapeHtml(v.name)}', '${escapeHtml(v.phone)}', '${escapeHtml(v.skills)}', '${escapeHtml(v.location)}', ${v.available})">Edit</button>
                    <button class="btn btn-danger btn-sm" onclick="deleteVolunteer(${v.id})">Delete</button>
                </td>
            </tr>
        `).join("");
    } catch (err) {
        showToast(err.message, true);
    }
}

function editVolunteer(id, name, phone, skills, location, available) {
    document.getElementById("volEditId").value = id;
    document.getElementById("volId").value = id;
    document.getElementById("volId").disabled = true;
    document.getElementById("volName").value = name;
    document.getElementById("volPhone").value = phone;
    document.getElementById("volSkills").value = skills;
    document.getElementById("volLocation").value = location;
    document.getElementById("volAvailable").value = available ? "1" : "0";
    document.getElementById("volFormTitle").textContent = `Update Volunteer #${id}`;
    document.getElementById("volSubmitBtn").textContent = "Update Volunteer";
    document.getElementById("volCancelBtn").classList.remove("hidden");
}

function resetVolunteerForm() {
    document.getElementById("volunteerForm").reset();
    document.getElementById("volEditId").value = "";
    document.getElementById("volId").disabled = false;
    document.getElementById("volFormTitle").textContent = "Register Volunteer";
    document.getElementById("volSubmitBtn").textContent = "Add Volunteer";
    document.getElementById("volCancelBtn").classList.add("hidden");
}

async function deleteVolunteer(id) {
    if (!confirm(`Delete volunteer #${id}?`)) return;
    try {
        await apiFetch(`/volunteers/${id}`, { method: "DELETE" });
        showToast("Volunteer deleted");
        loadVolunteers();
    } catch (err) {
        showToast(err.message, true);
    }
}

/* ---------------- 5. ACTIVITY HISTORY (Doubly Linked List) ---------------- */
async function loadHistory() {
    try {
        const list = await apiFetch(`/history?order=${historyOrder}`);
        const tbody = document.getElementById("historyBody");
        if (list.length === 0) {
            tbody.innerHTML = `<tr><td colspan="4">No activity history recorded yet.</td></tr>`;
            return;
        }
        tbody.innerHTML = list.map(h => `
            <tr>
                <td>#${h.id}</td>
                <td><span class="badge badge-medium">${escapeHtml(h.module)}</span></td>
                <td>${escapeHtml(h.description)}</td>
                <td>${escapeHtml(h.datetime)}</td>
            </tr>
        `).join("");
    } catch (err) {
        showToast(err.message, true);
    }
}

/* ---------------- EVENT LISTENERS ---------------- */
document.addEventListener("DOMContentLoaded", () => {
    document.querySelectorAll(".nav-item").forEach(btn => {
        btn.addEventListener("click", () => switchPage(btn.dataset.page));
    });

    document.getElementById("menuToggle").addEventListener("click", () => {
        document.getElementById("sidebar").classList.add("open");
    });
    document.getElementById("sidebarClose").addEventListener("click", () => {
        document.getElementById("sidebar").classList.remove("open");
    });
    document.getElementById("refreshBtn").addEventListener("click", async () => {
        const btn = document.getElementById("refreshBtn");
        btn.disabled = true;
        btn.textContent = "↻ Refreshing...";
        try {
            await loadCurrentPage();
            showToast("Data refreshed");
        } finally {
            btn.disabled = false;
            btn.textContent = "↻ Refresh";
        }
    });

    window.addEventListener("hashchange", () => {
        const hashPage = window.location.hash.replace("#", "");
        if (pageTitles[hashPage] && hashPage !== currentPage) {
            switchPage(hashPage, false);
        }
    });

    /* Resource Form */
    document.getElementById("resourceForm").addEventListener("submit", async (e) => {
        e.preventDefault();
        const editId = document.getElementById("resEditId").value;
        const name = document.getElementById("resName").value.trim();
        const category = document.getElementById("resCategory").value;
        const quantity = parseInt(document.getElementById("resQuantity").value, 10);
        const location = document.getElementById("resLocation").value.trim();

        if (!name || !location || isNaN(quantity) || quantity < 0) {
            showToast("Please enter valid resource name, location, and quantity.", true);
            return;
        }
        const payload = { name, category, quantity, location };
        try {
            if (editId) {
                await apiFetch(`/resources/${editId}`, { method: "PUT", body: JSON.stringify(payload) });
                showToast("Resource updated");
            } else {
                await apiFetch("/resources", { method: "POST", body: JSON.stringify(payload) });
                showToast("Resource added successfully!");
            }
            resetResourceForm();
            await loadResources();
        } catch (err) {
            showToast(err.message, true);
        }
    });
    document.getElementById("resCancelBtn").addEventListener("click", resetResourceForm);
    document.getElementById("resSearch").addEventListener("input", loadResources);

    /* Request Form & Process Next */
    document.getElementById("requestForm").addEventListener("submit", async (e) => {
        e.preventDefault();
        const payload = {
            person_name: document.getElementById("reqPerson").value.trim(),
            required_resource: document.getElementById("reqResource").value.trim(),
            quantity: parseInt(document.getElementById("reqQuantity").value, 10),
            location: document.getElementById("reqLocation").value.trim(),
            contact: document.getElementById("reqContact").value.trim(),
            priority: document.getElementById("reqPriority").value
        };
        try {
            await apiFetch("/requests", { method: "POST", body: JSON.stringify(payload) });
            showToast("Emergency request submitted");
            e.target.reset();
            loadRequests();
        } catch (err) {
            showToast(err.message, true);
        }
    });

    document.getElementById("processNextBtn").addEventListener("click", async () => {
        try {
            const res = await apiFetch("/requests/process", { method: "POST" });
            if (res.request) {
                showToast(`Processed #${res.request.id} (${res.request.priority}) for ${res.request.person_name}`);
            } else {
                showToast("No pending requests to process");
            }
            loadRequests();
        } catch (err) {
            showToast(err.message, true);
        }
    });
    document.getElementById("reqSearch").addEventListener("input", loadRequests);

    /* Volunteer Form & Round-Robin Assign */
    document.getElementById("volunteerForm").addEventListener("submit", async (e) => {
        e.preventDefault();
        const editId = document.getElementById("volEditId").value;
        const volIdVal = document.getElementById("volId").value.trim();
        const payload = {
            name: document.getElementById("volName").value.trim(),
            phone: document.getElementById("volPhone").value.trim(),
            skills: document.getElementById("volSkills").value.trim(),
            location: document.getElementById("volLocation").value.trim(),
            available: document.getElementById("volAvailable").value === "1"
        };
        if (!editId && volIdVal !== "") {
            payload.id = parseInt(volIdVal, 10);
        }
        try {
            if (editId) {
                await apiFetch(`/volunteers/${editId}`, { method: "PUT", body: JSON.stringify(payload) });
                showToast("Volunteer updated");
            } else {
                const res = await apiFetch("/volunteers", { method: "POST", body: JSON.stringify(payload) });
                showToast(res.message || "Volunteer registered successfully!");
            }
            resetVolunteerForm();
            loadVolunteers();
        } catch (err) {
            showToast(err.message, true);
        }
    });
    document.getElementById("volCancelBtn").addEventListener("click", resetVolunteerForm);
    document.getElementById("volSearch").addEventListener("input", loadVolunteers);

    document.getElementById("assignVolBtn").addEventListener("click", async () => {
        try {
            const res = await apiFetch("/volunteers/assign", { method: "POST" });
            const banner = document.getElementById("assignedBanner");
            if (res.volunteer) {
                const v = res.volunteer;
                banner.innerHTML = `✅ <strong>Assigned Volunteer:</strong> #${v.id} ${escapeHtml(v.name)} | Skills: ${escapeHtml(v.skills)} | Phone: ${escapeHtml(v.phone)} | Location: ${escapeHtml(v.location)}`;
                banner.classList.remove("hidden");
                showToast(`Assigned ${v.name}`);
            } else {
                banner.classList.add("hidden");
                showToast("No available volunteers to assign", true);
            }
        } catch (err) {
            showToast(err.message, true);
        }
    });

    /* History Sort */
    document.getElementById("sortNewestBtn").addEventListener("click", () => {
        historyOrder = "newest";
        document.getElementById("sortNewestBtn").classList.add("active-sort");
        document.getElementById("sortOldestBtn").classList.remove("active-sort");
        loadHistory();
    });
    document.getElementById("sortOldestBtn").addEventListener("click", () => {
        historyOrder = "oldest";
        document.getElementById("sortOldestBtn").classList.add("active-sort");
        document.getElementById("sortNewestBtn").classList.remove("active-sort");
        loadHistory();
    });

    /* Initial Load - preserve active page on browser refresh */
    const initialPage = window.location.hash.replace("#", "") || "dashboard";
    switchPage(initialPage, false);
});
