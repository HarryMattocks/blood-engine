# Blood on Rails' fork of Blood

This is [Blood](https://github.com/anomalyco/blood) v0.0.25 with the changes [Blood on Rails](https://github.com/HarryMattocks/blood-on-rails) needs. The compiler is the stock release; only packages change.

| Change | Files | Why |
|---|---|---|
| `http.Outcome.Detach` | `pkg/http/server/exchange.blood`, `pkg/http/server/app_service.blood`, `pkg/http/h1/conn.blood`, `pkg/http/server/worker.blood` | A proxy can hand over a WebSocket request unanswered, so the app behind it accepts or refuses it. Stock Blood must send `101` first. |

The branch is `rails`. Keep each change small, tested and free of Rails, so it can be offered upstream.

## Follow a new Blood release

```sh
git fetch upstream --tags
git rebase --onto v0.0.26 v0.0.25 rails
blood check pkg/http
blood test pkg/http/edge_primitives_tests.blood pkg/http/exchange_tests.blood
```

Then push, and write the new commit in `ENGINE` in Blood on Rails.
