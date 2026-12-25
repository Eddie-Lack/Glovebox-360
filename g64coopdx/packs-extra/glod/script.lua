-- Glod: pod racing. The race runs in the game (game.pod). This script reads the host's options, asks for the track's
-- scale, gives the race its racing line and decks, and starts it in any level that has a track.


-- A road: a track that Glod builds itself (make_roads.py). Every track is a road.
-- ROADS BEGIN (written by make_roads.py)
local ROADS = {
  [0] = { "lap", 300, 300, 300,
    "gyAf_ngcEYgxef_1gbGYgw6gADgaIYgwVgASgZLYgvygAggYOYgvPgAugXRYgurgA9gWTYguIgBLgVWYgtkgBZgUYYgtBgBngTbY" ..
    "gsdgB2gSeYgr6gCEgRgYgrXgCSgQjYgqzgCggPlYgqQgCvgOoYgpsgC9gNrYgpJgDLgMtYgolgDbgLwYgoCgDqgKyYgnfgD2gJ1Y" ..
    "gm7gD-gI4YgmYgEFgH6Ygl0gEJgG9YglRgEMgGAYgktgENgFCYgkKgEKgEFYgjmgEAgDHYgjDgDwgCKYgifgDggBNYgh8gDWgAPY" ..
    "ghZgDPf_SYgg1gDKf-UYggSgDHf9XYgfugDHf8ZYgfLgDIf7cYgengDIf6fYgeEgDIf5hYgdhgDIf4kYgc9gDIf3mYgcagDIf2pY" ..
    "gb2gDIf1sYgbTgDIf0uYgavgDIfzxYgaMgDIfy0YgZogDIfx2YgZFgDIfw5YgYhgDIfv7YgX-gDFfu-YgXbgC8fuBYgW3gCtftDY" ..
    "gWUgCdfsGYgVxgCOfrIYgVOgCAfqKYgUqgByfpNYgUFgBjfoRYgTfgBVfnVYgS3gBIfmaYgSMgA6fliYgRfgAqfkrYgQvgAbfj3Y" ..
    "gP9gAPfjFYgPJgAKfiVYgOSgAKfhoYgNagAKfg9YgMggAKfgUYgLkgAKffuYgKmgAKffLYgJngAKfeqYgIngAKfeNYgHlgAKfdyY" ..
    "gGjgAKfdaYgFfgAKfdFYgEagAKfczYgDVgAKfclYgCPgAKfcZYgBJgAKfcRYgACgAKfcLYf-7gAKfcJYf90gAKfcKYf8ugAKfcOY" ..
    "f7ngAJfcVYf6hgAHfcfYf5bgAHfcsYf4WgAOfc8Yf3SgAdfdQYf2PgAtfdmYf1NgA4fd_Yf0MgA6fecYfzMgA5fe7YfyOgA3ffdY" ..
    "fxRgA3fgCYfwWgA3fgpYfvdgA3fhTYfumgA3fh_YftwgA3fiuYfs9gA3fjfYfsMgA3fkSYfregA2flIYfqxgA2fl_YfqIgA4fm5Y" ..
    "fphgA6fn0Yfo8gA_fowYfoagBHfpvYfn8gBWfqvYfnggBofrwYfnHgB2fsyYfmwgB8ft1YfmdgB7fu6YfmNgB4fv_YfmAgB5fxEY" ..
    "fl2gB6fyKYflvgB6fzRYflrgB1f0YYflqgBqf1fYfltgBcf2lYflzgBUf3sYfl8gBSf4yYfmHgBUf54YfmWgBVf6-YfmogBVf8CY" ..
    "fm-gBVf9GYfnWgBVf-JYfnxgBVf_KYfoPgBVgAKYfowgBVgBJYfpRgBVgCHYfp1gBXgDFYfqZgBWgECYfq9gBQgE_YfrggBGgF8Y" ..
    "fsDgA9gG6YfsngA6gH3YftKgA7gI1YftugA8gJyYfuSgA8gKvYfu1gA8gLsYfvXgA8gMrYfv4gA8gNpYfwXgA8gOqYfwxgA8gPrY" ..
    "fxHgA8gQvYfxagA8gRzYfxogA8gS4YfxygA8gT_Yfx9gA8gVFYfyHgA7gWLYfyTgA7gXRYfyigA8gYWYfy2gBAgZaYfzOgBGgadY" ..
    "fzqgBOgbeYf0IgBZgceYf0rgBogdcYf1QgB3geYYf15gCFgfSYf2lgCTggJYf3VgChgg-Yf4HgCwghwYf48gC-gifYf50gDMgjLY" ..
    "f6rgDagj3Yf7jgDngkjYf8agD0glQYf9NgECgmAYf9-gEUgm0Yf-sgEhgnqYf_XgEmgoiYf_-gEmgpdYgAjgEggqZYgBHgEUgrXY" ..
    "gBqgEEgsUYgCNgD1gtSYgCxgDnguPYgDUgDYgvNYgD4gDKgwKYgEbgC8gxHYgE_gCugyFYgFigCggzCYgGFgCSg0AYgGpgCDg09Y" ..
    "gHPgB1g15YgH2gBng20YgIfgBZg3uYgJLgBMg4lYgJ6gA-g5bYgKqgAwg6OYgLegAhg6_YgMTgARg7uYgNKgACg8aYgODf_zg9EY" ..
    "gO-f_kg9rYgP7f_Xg-QYgQ5f_Jg-yYgR5f-7g_RYgS6f-tg_tYgT9f-fhAGYgVAf-RhAcYgWEf-DhAwYgXJf91hBAYgYPf9nhBOY" ..
    "gZVf9YhBYYgabf9KhBfYgbif8_hBiYgcpf83hBjYgdwf8xhBhYge2f8uhBbYgf9f8thBTYghDf8thBHYgiIf8uhA4YgjNf8uhAmY" ..
    "gkQf8uhARYglTf8ug_5YgmVf8ug_eYgnVf8ug_BYgoUf8ug-gYgpSf8ug99YgqNf8ug9XYgrHf8ug8uYgsAf8ug8DYgs2f8ug7VY" ..
    "gtqf8ug6lYgucf8ug5zYgvMf8ug4_Ygv5f8ug4IYgwkf8ug3QYgxNf8ug2WYgxzf8ug1aYgyWf8ug0cYgy2f8ugzdYgzTf8ugydY" ..
    "gzuf8ugxbYg0Gf8ugwYYg0af8ugvUYg0sf8uguQYg07f8ugtKYg1Gf8ugsFYg1Pf8ugq-Yg1Uf8ygp3Yg1Wf89goxYg1Vf9LgnqY" ..
    "g1Rf9bgmjYg1Kf9pglcYg0_f93gkWYg0yf-FgjRYg0hf-TgiMYg0Of-hghIYgz3f-vggEYgzef-9gfCYgzBf_LgeCYgyhf_ZgdCY",
    "",
    "" },
  [1] = { "lap", 300, 300, 300,
    "gHCgBLgyJYgHpgBagxIYgIOgBpgwGYgI0gB4gvEYgJagCIguCYgKAgCXgtBYgKmgCmgr_YgLMgC1gq9YgLygDEgp7YgMXgDUgo6Y" ..
    "gM9gDlgn4YgNjgD1gm2YgOJgEAgl1YgOvgEEgkzYgPVgEEgjxYgP7gD-givYgQhgDvghuYgRHgDdggsYgRtgDQgfqYgSTgDLgepY" ..
    "gS5gDJgdnYgTfgDIgclYgUFgDHgbjYgUqgDIgaiYgVQgDIgZgYgV2gDIgYeYgWcgDIgXdYgXCgDIgWbYgXogDIgVZYgYOgDIgUYY" ..
    "gY0gDIgTWYgZagDIgSUYgaAgDIgRSYgamgDIgQRYgbMgDIgPPYgbygDIgONYgcYgDIgNMYgc-gDIgMKYgdkgDIgLIYgeKgDIgKHY" ..
    "gevgDFgJFYgfVgDFgIDYgf7gDNgHBYgghgDcgGAYghHgDtgE-YghtgD9gD8YgiUgEPgC7Ygi6gEegB5YgjdgElgA2Ygj_gElf_yY" ..
    "gkegEif-tYgk4gEif9mYglNgEif8dYglegEif7TYglrgEif6IYgl0gEif49Ygl4gEif3xYgl3gEif2lYglzgEif1aYglqgEif0OY" ..
    "glcgEifzEYglKgEhfx6Ygk0gEhfwxYgkagEjfvqYgj7gEkfulYgjZgEpfthYgiygE0fsgYgiIgFFfrhYghagFVfqkYggpgFdfpqY" ..
    "gf1gFefozYge9gFbfoAYgeDgFSfnQYgdGgFDfmjYgcGgE0fl6YgbEgEvflUYgaAgEyfkzYgY6gEzfkVYgXzgEqfj8YgWqgEbfjnY" ..
    "gVggEJfjWYgUVgD6fjKYgTJgDrfjDYgR9gDcfi_YgQygDMfi8YgPmgC8fi8YgOagCtfi9YgNOgCkfi-YgMCgCffi-YgK2gCcfi-Y" ..
    "gJqgCafi-YgIfgCafi-YgHTgCbfi-YgGHgCbfi-YgE7gCbfi-YgDvgCbfi-YgCjgCbfi-YgBXgCbfi-YgALgCbfi-Yf_AgCbfi-Y" ..
    "f90gCbfi-Yf8ogCbfi-Yf7cgCbfi-Yf6QgCbfi-Yf5EgCbfi-Yf34gCafi-Yf2sgCYfi-Yf1hgCbfi-Yf0VgCmfi-YfzJgC3fi-Y" ..
    "fx9gDIfi-YfwxgDXfi-YfvlgDmfi-YfuZgD1fi-YftOgEGfi-YfsCgEXfi-Yfq2gEifi-YfpqgEnfi-YfoegEnfi-YfnSgEhfi-Y" ..
    "fmGgEVfi-Yfk6gEEfi-YfjvgDzfi-YfijgDkfi-YfhXgDVfi-YfgLgDGfi-Yfe_gC3fi-YfdzgCnfi-YfcngCYfi9YfbbgCJfi9Y" ..
    "faQgB6fi8YfZEgBrfi-YfX4gBcfjCYfWsgBNfjJYfVhgA-fjUYfUXgAufjkYfTOgAffj5YfSHgAQfkSYfRBgABfkvYfP8f_yflQY" ..
    "fO6f_jfl1YfN6f_UfmeYfM9f_FfnKYfMCf-2fn6YfLKf-nfotYfKVf-YfpkYfJkf-JfqdYfI2f96fraYfILf9rfsYYfHkf9cftaY" ..
    "fHBf9LfudYfGif87fviYfGHf8xfwpYfFxf8ufxxYfFef8ufy7YfFQf8uf0GYfFHf8uf1RYfFBf8uf2cYfFAf8uf3oYfFEf8uf40Y" ..
    "fFMf8uf6AYfFYf8uf7KYfFpf8uf8UYfF-f8uf9dYfGXf8uf-lYfG1f8uf_qYfHXf8ugAuYfH6f8ugByYfIgf8ugC0YfJHf8ugD1Y" ..
    "fJtf8ugE2YfKTf8ugF4YfK5f8ugG6YfLff8ugH7YfMFf8ugI9YfMrf8ugJ_YfNQf8ugLBYfN2f8ugMCYfOcf8ugNEYfPCf8ugOGY" ..
    "fPof8ugPHYfQOf8ugQJYfQ0f8ugRLYfRaf8ugSMYfSAf8ugTOYfSmf8ugUQYfTMf8ugVSYfTyf8ugWTYfUYf8ugXVYfU-f8ugYXY" ..
    "fVkf8ugZYYfWKf8ugaaYfWwf8ugbcYfXVf8ugcdYfX7f8ugdfYfYhf8ugehYfZHf8ugfjYfZtf8uggkYfaTf8ughmYfa5f8ugioY" ..
    "fbff8ugjpYfcFf8ugkrYfcrf8ugltYfdRf8ugmvYfd3f8ugnwYfedf8ugoyYffDf8ugp0Yffof8ugq1YfgOf8ugr3Yfg0f8ugs5Y" ..
    "fhaf8ugt7YfiAf8ugu8Yfimf8ugv-YfjLf8ugxAYfjyf8ugyBYfkbf8ugzBYflFf8ug0AYflzf8ug08Yfmlf8ug11Yfnbf8ug2rY" ..
    "foTf8ug3eYfpOf8ug4OYfqMf8ug46YfrMf8ug5iYfsPf8ug6GYftUf8ug6mYfuaf8ug7DYfvif8ug7bYfwrf8tg7vYfx1f8ug7_Y" ..
    "fzAf8vg8KYf0Mf8xg8RYf1Yf83g8TYf2kf9Eg8RYf3vf9Ug8LYf46f9kg8AYf6Ff9zg7xYf7Of-Cg7dYf8Wf-Rg7GYf9df-gg6qY" ..
    "f-hf-wg6KYf_kf-_g5mYgAlf_Ng4-YgBjf_cg4TYgCff_sg3kYgDXf_8g2yYgENgANg18YgE_gAeg1DYgFugAtg0HYgGZgA8gzJY",
    "",
    "" },
  [8] = { "lap", 300, 300, 300,
    "gAAgImgakYgAAgI2gZYYgAAgJFgYLYgAAgJVgW_YgAAgJlgVyYgAAgJ0gUmYgAAgKDgTaYgAAgKRgSNYgAAgKfgRBYgAAgKtgP1Y" ..
    "gAAgK9gOoYgAAgLNgNcYgAAgLcgMPYgAAgLsgLDYgAAgL8gJ3YgAAgMLgIqYgAAgMbgHeYgAAgMrgGSYgAAgM6gFFYgAAgNKgD5Y" ..
    "gAAgNagCsYgAAgNogBgYgAAgN1gAUYgAAgODf_HYgAAgOTf97YgAAgOif8vYgAAgOyf7iYf__gPEf6WYf_-gPVf5JYgABgPff39Y" ..
    "gAGgPjf2xYgAOgPjf1lYgAcgPdf0aYgAxgPRfzQYgBKgPBfyIYgBpgOxfxDYgCNgOgfv_YgC1gOQfu-YgDigOAfuBYgEUgNxftHY" ..
    "gFKgNjfsQYgGDgNUfreYgHAgNEfqwYgIAgM0fqGYgJDgMkfpiYgKIgMUfpCYgLQgMGfonYgMZgL4foSYgNkgLpfoDYgOwgLafn5Y" ..
    "gP8gLMfn0YgRIgK9fnwYgSVgKufnwYgThgKefnyYgUtgKPfnyYgV6gKAfnyYgXGgJxfnyYgYTgJhfnyYgZfgJQfnyYgargI_fnyY" ..
    "gb4gIvfnyYgdEgIgfnyYgeQgIRfnyYgfdgICfnyYggpgHzfnyYgh2gHjfnyYgjCgHUfnyYgkOgHFfnyYglbgG2fnyYgmngGnfnyY" ..
    "gnzgGXfnyYgpAgGIfnyYgqMgF5fnyYgrZgFqfnyYgslgFbfnyYgtxgFMfnyYgu-gE8fnyYgwKgEtfnyYgxXgEefnyYgyjgEPfnyY" ..
    "gzvgEAfnyYg08gDwfnyYg2IgDhfnyYg3UgDSfnyYg4hgDDfnyYg5tgC0fnyYg66gClfnyYg8GgCVfnyYg9SgCGfnyYg-fgB3fnyY" ..
    "g_rgBofnyYhA3gBZfnyYhCEgBKfnyYhDQgA6fnyYhEdgArfnyYhFpgAcfnyYhG1gANfnyYhICf_-fnyYhJOf_ufnyYhKaf_efnxY" ..
    "hLnf_NfnwYhMzf_CfnzYhN_f-_fn4YhPLf-_foAYhQWf-_foOYhRgf-_fojYhSof-_fo8YhTuf-_fpbYhUxf-_fp_YhVyf-_fqnY" ..
    "hWvf-_frVYhXqf-_fsGYhYgf-_fs8YhZSf-_ft1YhaAf-_fuyYhaqf-_fvyYhbPf-_fw1Yhbuf-_fx7YhcJf-_fzCYhcef-_f0LY" ..
    "hcuf-_f1WYhc4f-_f2iYhc9f-_f3uYhc9f-_f46Yhc3f-_f6GYhcrf-_f7SYhcaf-_f8cYhcDf-_f9lYhbof-_f-tYhbHf-_f_yY" ..
    "hahf-_gA0YhZ3f-_gBzYhZIf-_gCwYhYVf-_gDoYhXdf-_gEdYhWjf-_gFNYhVkf-_gF6YhUjf-_gGhYhTff-_gHEYhSYf-_gHhY" ..
    "hRQf-_gH6YhQGf-_gINYhO7f-_gIaYhNvf-_gIiYhMjf-_gImYhLWf-_gIoYhKKf-_gInYhI-f-_gImYhHxf-_gImYhGlf-_gImY" ..
    "hFZf-_gImYhEMf-_gImYhDAf-_gImYhBzf-_gImYhAnf-_gImYg_bf-_gImYg-Of-_gImYg9Cf-_gImYg72f-_gImYg6pf-_gImY" ..
    "g5df-_gImYg4Qf-_gImYg3Ef-_gImYg14f-_gImYg0rf-_gImYgzff-_gIlYgyTf-_gIkYgxGf-_gImYgv6f-_gIsYguuf-_gIzY" ..
    "gtjf-_gJBYgsZf-_gJVYgrRf-_gJuYgqLf-_gKMYgpHf-_gKvYgoGf-_gLXYgnIf-_gMEYgmOf-_gM1YglXf-_gNqYgkkf-_gOjY" ..
    "gj2f-_gPgYgjMf-_gQgYginf-_gRjYgiHf-_gSoYghsf-_gTvYghWf-_gU4YghGf-_gWDYgg8f-_gXPYgg2f-_gYbYggzf-_gZnY" ..
    "ggyf-_ga0Yggzf-_gcAYgg0f-_gdMYgg0f-_geZYgg0f-_gflYgg0f-_ggxYgg1f-_gh-Ygg2f-_gjKYgg1f-_gkXYggxf-_gljY" ..
    "ggrf-_gmvYgggf-_gn7YggOf-_gpFYgf3f-_gqOYgfbf-_grVYge6f-_gsZYgeUf-_gtbYgdpf-_gubYgc5f-_gvXYgcGf_AgwPY" ..
    "gbOf_GgxDYgaTf_Sgx0YgZVf_hgygYgYTf_wgzHYgXPgAAgzpYgWIgAQg0GYgVAgAgg0eYgT2gAvg0xYgSqgA_g0-YgRfgBPg1FY" ..
    "gQSgBeg1IYgPGgBug1EYgN6gB8g08YgMvgCKg0tYgLlgCYg0ZYgKdgCng0AYgJXgC3gziYgITgDHgy_YgHSgDWgyXYgGUgDmgxqY" ..
    "gFagD1gw5YgEjgEFgwEYgDxgEVgvLYgDCgEkguOYgCYgE0gtOYgBzgFEgsLYgBTgFTgrGYgA4gFhgp_YgAigFugo2YgARgF9gnrY" ..
    "gAIgGMgmfYgACgGcglTYf__gGsgkHYf__gG8gi7YgAAgHMghuYgAAgHbggiYgAAgHogfWYgAAgH3geJYgAAgIGgc9YgAAgIWgbwY",
    "",
    "" },
  [9] = { "lap", 250, 40, 200,
    "gAAgDIfZVZgBRgDIfZTZgCigDHfZRZgDzgDHfZOZgFEgDHfZLZgGVgDHfZIZgHmgDGfZFZgI4gDGfZCZgKJgDGfY_ZgLagDGfY9Z" ..
    "gMrgDGfY7ZgN8gDGfY6ZgPNgDGfY7ZgQegDHfY8ZgRvgDHfY-ZgTAgDHfZDZgURgDHfZIZgVigDIfZPZgWzgDIfZYZgYDgDJfZhZ" ..
    "gZUgDJfZqZgalgDJfZyZgb1gDKfZ7ZgdGgDKfaEZgeXgDLfaNYgfngDLfaYYgg3gDMfakYgiHgDNfaxYgjXgDNfbAYgkmgDOfbRY" ..
    "gl1gDPfblYgnDgDQfb7YgoQgDRfcUXgpcgDSfcxXgqmgDUfdSXgrugDVfd4XgsygDXfejXgt0gDZffTXguygDbfgHXgvugDdfg-X" ..
    "gwmgDffh4XgxdgDifi1XgyQgDkfjzXgzBgDnfk0XgzwgDpfl2Xg0cgDsfm6Xg1GgDufoAXg1ugDxfpGXg2TgD0fqOXg22gD3frYX" ..
    "g3WgD6fsiXg30gD9fttXg4PgEAfu6Xg4ngEDfwIXg47gEGfxWXg5KgEKfymXg5VgENfz2Xg5bgERf1HXg5fgEVf2YXg5fgEZf3pX" ..
    "g5cgEcf46Xg5WgEgf6LXg5OgEkf7cXg5DgEof8sXg42gEsf98Xg4ngEvf_MXg4WgEzgAbXg4DgE2gBqXg3tgE6gC5Xg3WgE9gEGX" ..
    "g29gFAgFTXg2hgFDgGfXg2CgFHgHrXg1hgFKgI0Xg08gFMgJ9Xg0VgFPgLEXgzrgFSgMJXgy-gFUgNNXgyOgFXgOOXgxbgFZgPOX" ..
    "gwmgFbgQLXgvugFcgRGXgu0gFdgR-Xgt4gFegS0Xgs5gFegTnXgr3gFegUYXgq0gFdgVFXgpvgFdgVwXgopgFcgWYXgnhgFagW-X" ..
    "gmYgFZgXiXglPgFXgYEXgkEgFVgYkXgi5gFTgZCXghtgFRgZeXggggFPgZ5XgfTgFMgaRXgeFgFKganXgc2gFHga7XgbngFEgbMX" ..
    "gaXgFBgbaXgZGgE-gblXgX1gE7gboXgWkgE3gbkXgVUgEzgbbXgUEgEvgbNXgS1gErga7XgRmgEmgaoXgQYgEigaTXgPJgEdgZ-X" ..
    "gN7gEZgZqXgMsgEUgZYXgLcgEQgZJXgKLgEMgY-XgI6gEIgY5XgHpgEEgY7XgGZgEAgZEXgFJgD8gZRXgD5gD4gZiXgCrgD1gZ2X" ..
    "gBdgDxgaMXgAQgDugalXf_DgDqgbAXf93gDngbbXf8rgDkgb4Xf7fgDhgcVXf6TgDegcxXf5HgDcgdNXf36gDZgdoXf2tgDXgeCX" ..
    "f1ggDVgebXf0UgDTge4XfzJgDSgfWXfx-gDQgf2Xfw0gDPggWXfvqgDOgg3XfufgDNghXXftVgDLgh3XfsJgDLgiVXfq9gDKgixX" ..
    "fpwgDJgjKXfoigDJgjgXfnTgDIgjyXfmDgDIgj_XfkygDIgkFXfjhgDIgkHXfiQgDIgkFXfg_gDJgkBXffugDJgj6XfedgDJgjwX" ..
    "fdNgDKgjkXfb9gDLgjVXfaugDMgjDXfZggDNgiuXfYSgDOgiWXfXGgDPgh7XfV7gDQghdXfUxgDSgg6XfTqgDTggUXfSlgDVgfpX" ..
    "fRjgDXge6XfQlgDZgeGXfPqgDbgdOXfOygDegcUXfN8gDggbWXfNJgDjgaXXfMZgDmgZWXfLrgDogYTXfK_gDrgXPXfKWgDugWJX" ..
    "fJugDxgVDXfJJgDzgT7XfImgD2gSxXfIFgD5gRnXfHmgD8gQcXfHKgD_gPQXfGwgEBgODXfGagEEgM1XfGHgEHgLmXfF4gEKgKWX" ..
    "fFsgENgJGXfFkgEQgH2XfFfgEUgGlXfFdgEXgFTXfFdgEagECXfFggEdgCxXfFmgEggBgXfFugEjgAQXfF4gElf-_XfGEgEnf9vX" ..
    "fGTgEpf8fXfGjgEqf7QXfG1gErf6BXfHJgEsf4yXfHfgEsf3kXfH2gErf2WXfIOgEqf1JXfIpgEpfz8XfJEgEnfywXfJhgElfxkX" ..
    "fKAgEjfwZXfKggEhfvOXfLCgEefuFXfLngEbfs8XfMNgEZfr1XfM1gEWfquXfNfgETfppXfOMgEQfolXfO7gENfnjXfPtgEKfmkX" ..
    "fQigEHflmXfRagEFfkrXfSVgECfj0XfTTgD_fi_XfUSgD9fiMXfVUgD6fhcXfWXgD3fgvYfXcgD0fgEYfYigDyffbYfZpgDvfe0Y" ..
    "faxgDsfeQYfb7gDqfdtYfdFgDnfdMYfeQgDlfctYffcgDifcQZfgogDgfb1Zfh1gDefbbZfjCgDcfbDZfkQgDafasZflfgDYfaYZ" ..
    "fmugDWfaFZfn9gDVfZ1ZfpNgDUfZoZfqegDSfZeZfrvgDRfZWZfs_gDQfZQZfuQgDPfZMZfvigDPfZJZfwzgDOfZHZfyEgDNfZHZ" ..
    "fzVgDNfZHZf0mgDMfZJZf13gDLfZKZf3IgDLfZMZf4ZgDKfZOZf5qgDKfZRZf68gDKfZTZf8NgDJfZUZf9egDJfZVZf-vgDIfZWZ",
    "",
    "" },
  [10] = { "lap", 300, 300, 300,
    "gAAgOde-YYf__gOfe_hYf__gOifAqYgAAgOdfB0YgAAgOMfC9YgAAgN0fEGYgAAgNcfFPYgAAgNHfGYYgAAgMxfHhYgAAgMbfIrY" ..
    "gAAgMEfJ0YgAAgLtfK9YgAAgLWfMGYgAAgLAfNPYgAAgKqfOZYgAAgKVfPiYgAAgJ_fQrYgAAgJpfR0YgAAgJUfS9YgAAgI-fUGY" ..
    "gAAgIpfVQYgAAgITfWZYgAAgH9fXiYgAAgHofYrYgAAgHSfZ0YgAAgG7fa-YgAAgGjfcHYgAAgGMfdQYgAAgF2feZYgAAgFhffiY" ..
    "gAAgFLfgrYgAAgE2fh1YgAAgEgfi-YgAAgEKfkHYgAAgD0flQYgAAgDdfmZYgAAgDJfnjYgAAgC7fosYgAAgCxfp1YgAAgCqfq-Y" ..
    "gAAgCofsHYgAAgCpftQYgAAgCqfuaYgAAgCpfvjYgAAgCnfwsYgAAgClfx1YgAAgClfy-YgAAgCmf0IYgAAgClf1RYgAAgCkf2aY" ..
    "gAAgCif3jYgAAgCcf4sYgAAgCOf51YgAAgB6f6_YgAAgBqf8IYgAAgBjf9RYgAAgBgf-aYgAAgBff_jYf__gBggAtYf__gBjgB2Y" ..
    "gAAgBggC_YgADgBRgEIYgAHgA6gFRYgAPgAmgGaYgAbgAagHiYgAqgAUgIqYgA9gAQgJwYgBUgANgK2YgBtgALgL6YgCKgAKgM-Y" ..
    "gCrgAKgN_YgDOgAKgO_YgD1gAKgP9YgEegAJgQ6YgFLgAIgR0YgF6gAGgSsYgGsgAEgThYgHggACgUUYgIXgABgVEYgJRgAAgVyY" ..
    "gKMgAAgWdYgLJgAAgXFYgMIgAAgXqYgNJgAAgYMYgOMgAAgYqYgPQgAAgZGYgQVgAAgZdYgRbgAAgZyYgSigAAgaDYgTqgAAgaRY" ..
    "gUzgAAgabYgV7gAAgahYgXFgAAgakYgYOgAAgajYgZXgAAgafYgaggAAgaXYgbogAAgaMYgcwgAAgZ9Ygd2gAAgZrYge8gAAgZVY" ..
    "ggBgAAgY8YghEgAAgYgYgiGgAAgYAYgjHgAAgXdYgkFgAAgW3YglCgAAgWOYgl8gAAgViYgm1gAAgUzYgnrgAAgUCYgoegAAgTOY" ..
    "gpPgAAgSYYgp-gAAgRfYgqpgAAgQkYgrRgAAgPnYgr3gAAgOoYgsZgAAgNoYgs4gAAgMmYgtUgAAgLiYgttgAAgKdYguCgAAgJXY" ..
    "guUgAAgIQYguigAAgHIYgusgAAgGAYguzgAAgE3Ygu3gAAgDuYgu5gAAgClYgu5gAAgBbYgu4gAAgASYgu4gAAf_JYgu4gAAf-AY" ..
    "gu4gAAf83Ygu4gAAf7tYgu4gAAf6kYgu4gAAf5bYgu4gAAf4SYgu4gAAf3JYgu4gAAf2AYgu4gAAf02Ygu3gAAfztYgu3gAAfykY" ..
    "gu5gAAfxbYgu9gAAfwSYgvEgAAfvJYgvQgAAfuBYgvggAAfs5Ygv0gAAfrzYgwOgAAfqvYgwqgAAfprYgxEgAAfonYgxfgAAfniY" ..
    "gx3gAAfmdYgyKgAAflXYgyYgAAfkPYgyjgAAfjHYgypgAAfh-YgyrgAAfg0YgyqgAAffrYgykgAAfeiYgyagAAfdaYgyMgAAfcSY" ..
    "gx6gAAfbLYgxigAAfaGYgxHgAAfZCYgwtgAAfX-YgwSgAAfW6Ygv3gAAfV1Ygvif__fUvYgvSf_9fToYgvFgAAfSgYgu9gAMfRXY" ..
    "gu5gAbfQOYgu3gAofPFYgu3gA0fN8Ygu4gA_fMzYgu4gBLfLpYgu4gBXfKgYgu4gBifJXYgu4gBufIOYgu4gB5fHFYgu4gCFfF8Y" ..
    "gu4gCRfEyYgu4gCffDpYgu4gCsfCgYgu4gC5fBXYgu5gDFfAOYgu5gDQe_EYgu3gDce97YguzgDne8yYgutgDye7pYgujgD-e6hY" ..
    "guWgEJe5ZYguEgEVe4SYgtwgEge3MYgtYgEre2GYgs8gE3e1DYgsdgFCe0AYgr7gFOey_YgrWgFZeyAYgqugFkexDYgqDgFwewIY" ..
    "gpVgF7evPYgolgGHeuYYgnxgGSetkYgm8gGdesyYgmEgGpesDYglJgG0erXYgkNgG_equYgjOgHLeqIYgiOgHYepkYghNgHlepEY" ..
    "ggJgHyeonYgfFgH-eoOYgd_gIKen4Ygc4gIVenlYgbxgIgenWYgapgIrenKYgZggI3enCYgYXgJCem9YgXOgJOem8YgWEgJZem-Y" ..
    "gU8gJlenEYgTzgJwenOYgSrgJ7enbYgRkgKHensYgQdgKSeoAYgPYgKeeoXYgOUgKpeoyYgNRgK0epQYgMQgLAepyYgLRgLLeqWY" ..
    "gKTgLWeq-YgJYgLieroYgIegLuesWYgHngL7etGYgGygMJet4YgGAgMVeuuYgFQgMhevlYgEkgMsewfYgD6gM3exbYgDTgNCeyZY" ..
    "gCvgNOezZYgCOgNZe0aYgBxgNle1dYgBXgNwe2hYgBAgN8e3nYgAsgOIe4uYgAdgOVe51YgAQgOde69YgAIgOge8GYgADgOee9PY",
    "",
    "" },
  [11] = { "lap", 300, 300, 300,
    "f84gAtf-cYf83gAuf_lYf83gAvgAuYf84gAygB3Yf84gA4gDAYf84gBBgEJYf84gBKgFSYf84gBQgGbYf84gBVgHlYf84gBdgIuY" ..
    "f84gBogJ3Yf84gB3gLAYf84gCHgMJYf84gCXgNSYf84gCogObYf84gC1gPkYf84gC8gQtYf84gC8gR2Yf84gC5gS_Yf84gC5gUIY" ..
    "f84gC5gVRYf84gC5gWaYf84gC5gXjYf84gC5gYtYf84gC5gZ2Yf84gC5ga_Yf84gC5gcIYf84gC5gdRYf84gC5geaYf84gC5gfjY" ..
    "f84gC5ggsYf84gC5gh1Yf84gC5gi-Yf84gC5gkHYf84gC5glQYf84gC5gmZYf84gC5gniYf84gC5gorYf84gC5gp1Yf84gC5gq-Y" ..
    "f84gC5gsHYf84gC5gtQYf84gC5guZYf84gC5gviYf84gC5gwrYf84gC5gx0Yf84gC5gy9Yf84gC5g0GYf83gC5g1PYf83gC5g2YY" ..
    "f86gC5g3hYf89gC4g4qYf9DgC5g5zYf9NgC6g67Yf9agC-g8DYf9qgDCg9LYf98gDEg-RYf-SgDEg_XYf-rgDEhAcYf_GgDDhBgY" ..
    "f_lgDBhCiYgAGgC_hDjYgApgC-hEjYgBQgC-hFhYgB5gC-hGeYgCkgC-hHZYgDSgDAhIRYgECgDChJIYgE0gC_hJ9YgFpgCzhKwY" ..
    "gGfgChhLhYgHYgCPhMPYgITgCAhM7YgJPgByhNkYgKNgBkhOLYgLMgBWhOvYgMNgBHhPQYgNQgA5hPvYgOTgAqhQLYgPYgAahQkY" ..
    "gQdgALhQ6YgRkgAChRNYgSrgAAhReYgTzgAAhRrYgU7gAAhR1YgWEgAAhR9YgXNgAAhSBYgYWgAAhSCYgZfgAAhSAYgaogAAhR7Y" ..
    "gbwgAAhRzYgc5gAAhRoYgeAgAAhRaYgfHgAAhRKYggOgAAhQ2YghTgAAhQfYgiYgAAhQFYgjbgAAhPpYgkdgAAhPJYgldgAAhOnY" ..
    "gmdgAAhOCYgnagAAhNbYgoWgAAhMxYgpQgAAhMFYgqIgAAhLWYgq_gAAhKlYgrzgAAhJyYgslgAAhI9YgtUgAAhIFYguCgAAhHMY" ..
    "gusgAAhGRYgvVgAAhFUYgv6gAAhEVYgwegAAhDVYgw-gAAhCUYgxcgAAhBRYgx3gAAhANYgyPgAAg_IYgykgAAg-CYgy2gAAg88Y" ..
    "gzFgAAg70YgzRgAAg6sYgzagAAg5jYgzggAAg4bYgzjgAAg3SYgzlgAAg2JYgzlgAAg1AYgzkgAAgz2YgzkgAAgytYgzkgAAgxkY" ..
    "gzkgAAgwbYgzkgAAgvSYgzkgAAguJYgzjgAAgtAYgzkgAAgr3YgzmgAAgquYgzrgAAgplYgz1gAAgodYg0DgAAgnVYg0VgAAgmOY" ..
    "g0rgAAglJYg1HgAAgkFYg1hgAAgjBYg18gAAgh9Yg2WgAAgg5Yg2sgAAgfzYg29gAAgesYg3JgAAgdkYg3SgAAgcbYg3XgAAgbSY" ..
    "g3XgAAgaJYg3UgAAgZAYg3MgAAgX4Yg3AgAAgWwYg2xgAAgVoYg2cgAAgUiYg2DgAAgTeYg1ogAAgSaYg1OgAAgRVYg0ygAAgQSY" ..
    "g0agAAgPNYg0HgAAgOGYgz4gAAgM_YgztgAAgL3YgzngAAgKuYgzkgAAgJlYgzjgAAgIcYgzjgAAgHTYgzkgAAgGKYgzkgAAgFAY" ..
    "gzkgAAgD3YgzkgAAgCuYgzkgAAgBlYgzlgAAgAcYgzlgAAf_TYgzjgAAf-KYgzhgAAf9BYgzcgAAf74YgzUgAAf6wYgzJgAAf5nY" ..
    "gy6gAAf4gYgypgAAf3ZYgyVgAAf2TYgx-gAAf1NYgxkgAAf0JYgxHgAAfzGYgwngAAfyEYgwEgAAfxEYgvfgAAfwFYgu4gAAfvHY" ..
    "guNgAAfuMYgthgAAftSYgsygAAfsaYgsAgAAfrkYgrNgAAfqwYgqXgAAfp_YgpggAAfpPYgomgAAfoiYgnrgAAfn4YgmtgAAfnQY" ..
    "glvgAAfmrYgkugAAfmIYgjtgAAfloYgiqgAAflKYghmgAAfkwYgghgAAfkYYgfbgAAfkEYgeUgAAfjyYgdMgAAfjjYgcEgAAfjXY" ..
    "ga7gAAfjPYgZzgAAfjJYgYqgAAfjGYgXhgAAfjHYgWYgAAfjKYgVPgAAfjRYgUGgAAfjaYgS-gAAfjmYgR3gAAfj2YgQwgAAfkIY" ..
    "gPqgAAfkeYgOlgAAfk2YgNigAAflRYgMfgAAflvYgLegAAfmQYgKegAAfmzYgJfgAAfnZYgIjgAAfoCYgHogAAfotYgGvgAAfpbY" ..
    "gF3gAAfqLYgFCgAAfq9YgEPgAAfrxYgDfgAAfsnYgCwgAAftgYgCEgAAfuaYgBbgAAfvWYgA0gAAfwUYgAPgAAfxTYf_tgAAfyUY" ..
    "f_OgAAfzWYf-ygAAf0aYf-Yf_-f1eYf-Cf_9f2kYf9vgACf3qYf9egAPf4xYf9QgAef55Yf9GgApf7BYf8_gAsf8KYf87gAtf9TY",
    "",
    "" },
  [12] = { "lap", 300, 300, 300,
    "g88gKUg50Yg88gKkg4oYg88gK0g3bYg88gLDg2PYg88gLRg1CYg88gLegz2Yg88gLtgyqYg88gL-gxdYg88gMPgwRYg88gMZgvFY" ..
    "g88gMbgt4Yg88gMbgssYg88gMbgrfYg88gMbgqTYg88gMbgpHYg88gMcgn6Yg88gMegmuYg88gMdgliYg88gMSgkVYg88gMAgjJY" ..
    "g88gL0gh8Yg88gL1ggwYg88gL_gfkYg88gMLgeXYg88gMagdLYg88gMqgb_Yg88gM6gayYg89gNIgZmYg8-gNVgYZYg87gNkgXNY" ..
    "g82gN0gWBYg8ugOFgU1Yg8ggOVgTqYg8LgOmgSgYg7ygO1gRYYg7TgPAgQTYg6vgPEgPPYg6HgPDgOOYg5agPAgNRYg4ogO8gMXY" ..
    "g3ygO2gLgYg25gOtgKuYg18gOhgKAYg08gOSgJWYgz5gOCgIyYgy0gN0gISYgxsgNmgH3YgwjgNXgHiYgvYgNHgHTYguMgM3gHJY" ..
    "gtAgMmgHEYgr0gMXgHAYgqngMHgHAYgpbgL4gHCYgoPgLpgHCYgnCgLagHCYgl2gLLgHCYgkpgK7gHCYgjdgKpgHCYgiRgKcgHCY" ..
    "ghEgKWgHCYgf4gKXgHCYgesgKZgHCYgdfgKZgHCYgcTgKZgHCYgbGgKZgHCYgZ6gKagHCYgYugKcgHCYgXhgKagHCYgWVgKQgHCY" ..
    "gVJgKAgHCYgT8gJugHCYgSwgJfgHCYgRjgJQgHCYgQXgJBgHCYgPLgIygHCYgN-gIjgHCYgMygITgHCYgLlgIDgHCYgKZgHxgHCY" ..
    "gJNgHhgHCYgIAgHRgHCYgG0gHCgHCYgFogGzgHCYgEbgGkgHCYgDPgGUgHCYgCCgGGgHCYgA2gF0gHCYf_qgFkgHCYf-dgFegHCY" ..
    "f9RgFqgHCYf8FgF-gHCYf64gGMgHCYf5sgGOgHCYf4fgGMgHCYf3TgGLgHCYf2HgGLgHCYf06gGLgHCYfzugGLgHCYfyigGNgHBY" ..
    "fxVgGOgHAYfwJgGJgHDYfu9gF-gHIYftxgFugHQYfsmgFegHeYfrcgFPgHzYfqUgE_gIMYfpOgEvgIrYfoLgEfgJPYfnKgEQgJ3Y" ..
    "fmNgEAgKlYflSgDwgLWYfkcgDhgMMYfjqgDSgNFYfi8gDFgOCYfiSgC3gPCYfhtgCogQFYfhOgCYgRLYfgzgCIgSSYfgegB4gTbY" ..
    "fgOgBpgUmYfgEgBZgVyYff_gBKgW-Yff_gA6gYKYfgFgAqgZWYfgRgAZgaiYfgigAIgbsYfg5f_-gc1YfhUf_9gd9Yfh1f__gfCY" ..
    "fibgAAggEYfjFgAAghDYfj0gAAgiAYfkngAAgi4YflfgAAgjtYfmZgAAgkdYfnYgAAglKYfoZgAAglxYfpdgAAgmUYfqkgAAgmxY" ..
    "frsgAAgnKYfs2gAAgndYfuBgAAgnqYfvNgAAgnyYfwZgAAgn2YfxmgAAgn4YfyygAAgn3Yfz-gAAgn2Yf1LgAAgn2Yf2XgAAgn2Y" ..
    "f3jgAAgn2Yf4wgAAgn2Yf58gAAgn2Yf7JgAAgn2Yf8VgAAgn2Yf9hgAAgn2Yf-ugAAgn2Yf_6gAAgn2YgBGgAAgn2YgCTgAAgn2Y" ..
    "gDfgAAgn2YgEsgAAgn2YgF4gAAgn2YgHEgAAgn2YgIRgAAgn2YgJdgAAgn1YgKpgAAgn0YgL2gAAgn2YgNCgAAgn8YgOOgAAgoDY" ..
    "gPZgAAgoRYgQjgAAgolYgRrgAAgo-YgSxgAAgpcYgT1gAAgp_YgU2gAAgqnYgV0gAAgrUYgWugAAgsFYgXlgAAgs6YgYYgAAgtzY" ..
    "gZGgAAguwYgZwgAAgvwYgaVgAAgwzYga1gAAgx4YgbQgAAgy_YgbmgAAg0IYgb2gAAg1TYgcAgAAg2fYgcGgAAg3rYgcJgAAg43Y" ..
    "gcKgAAg6EYgcJgAAg7QYgcIgAAg8cYgcIgAAg9pYgcIgAAg-1YgcIgAAhABYgcHgAAhBOYgcGgAAhCaYgcHgAAhDnYgcLgAAhEzY" ..
    "gcRgAAhF_YgccgAAhHLYgcugAAhIVYgdFgAAhJeYgdhgAAhKlYgeCgAAhLpYgeogABhMrYgfTgAFhNrYggDgARhOnYgg2gAghPfY" ..
    "ghugAwhQTYgipgA_hREYgjngBPhRwYgkpgBfhSXYgltgBuhS5Ygm0gB-hTWYgn8gCOhTuYgpGgCehUBYgqSgCthUOYgrdgC8hUVY" ..
    "gsqgDJhUYYgt2gDXhUUYgvCgDmhUMYgwNgD2hT9YgxXgEGhTpYgyfgEVhTQYgzlgElhSyYg0pgE1hSPYg1qgFEhRnYg2ogFUhQ6Y" ..
    "g3igFjhQJYg4ZgFzhPUYg5LgGDhObYg56gGShNeYg6kgGghMeYg7JgGuhLbYg7pgG8hKWYg8EgHLhJPYg8agHbhIGYg8rgHrhG7Y" ..
    "g80gH7hFvYg86gIKhEjYg89gIahDXYg89gIqhCLYg88gI6hA-Yg88gJJg_yYg88gJWg-mYg88gJlg9ZYg88gJ0g8NYg88gKEg7AY",
    "",
    "" },
  [15] = { "lap", 300, 300, 300,
    "fE2gHCgAqYfF7gHRgAWYfG_gHfgAFYfIEgHtf_zYfJIgH6f_hYfKNgIGf_OYfLRgITf-8YfMWgIhf-qYfNagIvf-XYfOfgI9f-FY" ..
    "fPjgJMf9yYfQogJaf9gYfRsgJof9OYfSxgJ3f87YfT1gKFf8pYfU6gKTf8XYfV-gKhf8EYfXDgKwf7yYfYHgK-f7gYfZMgLMf7OY" ..
    "faQgLaf67YfbUgLpf6pYfcZgL3f6WYfddgMHf6EYfeigMXf5yYffmgMjf5fYfgrgMof5NYfhvgMnf47Yfi0gMlf4oYfj4gMlf4WY" ..
    "fk9gMlf4EYfmBgMlf3xYfnGgMlf3fYfoKgMlf3MYfpPgMlf26YfqTgMlf2oYfrYgMjf2WYfscgMif2DYfthgMmf1xYfulgM0f1fY" ..
    "fvqgNGf1MYfwugNSf06YfxygNXf0nYfy3gNXf0VYfz7gNTf0DYf1AgNJfzwYf2EgM5fzeYf3JgMpfzLYf4NgMcfy5Yf5SgMPfynY" ..
    "f6WgMDfyVYf7bgL1fyCYf8fgLnfxvYf9jgLZfxdYf-ogLKfxMYf_ugK6fw9YgAzgKrfwwYgB5gKbfwmYgDAgKNfwgYgEHgJ_fwdY" ..
    "gFOgJyfwcYgGVgJkfwfYgHbgJWfwmYgIhgJIfwvYgJngI6fw7YgKsgIsfxLYgLxgIefxeYgM0gIQfxzYgN3gICfyMYgO4gH0fyoY" ..
    "gP4gHmfzGYgQ3gHYfznYgR0gHKf0LYgSvgG8f0xYgTpgGuf1aYgUhgGgf2GYgVXgGSf20YgWLgGEf3lYgW8gF3f4YYgXrgFpf5MY" ..
    "gYYgFaf6DYgZDgFKf68YgZrgE6f73YgaQgErf8zYgaygEdf9xYgbSgEPf-wYgbvgECf_xYgcJgD0gAzYgcfgDmgB2YgczgDYgC6Y" ..
    "gdFgDKgD_YgdTgC8gFEYgdegCugGKYgdlgCggHRYgdqgCSgIYYgdrgCEgJfYgdpgB2gKlYgdlgBogLsYgddgBagMzYgdSgBMgN5Y" ..
    "gdDgA-gO-YgcygAvgQDYgcegAigRHYgcHgAWgSKYgbtgAKgTMYgbQgABgUMYgawf_-gVMYgaNf_-gWJYgZogAAgXGYgZAgAAgYAY" ..
    "gYVgAAgY5YgXogAAgZvYgW4gAAgakYgWHgAAgbXYgVTgAAgcHYgUdgAAgc1YgTlgAAgdhYgSrgAAgeKYgRwgAAgewYgQygAAgfUY" ..
    "gP0gAAgf1YgO0gAAggTYgNygAAgguYgMvgAAghFYgLsgAAghbYgKogAAghvYgJjgAAgiCYgIfgAAgiUYgHagAAgimYgGWgAAgi4Y" ..
    "gFRgAAgjKYgENgAAgjdYgDIgAAgjvYgCEgAAgkBYgA_gAAgkTYf_7gAAgklYf-2gAAgk5Yf9zgAAglOYf8wgAAglmYf7vgAAgmCY" ..
    "f6wgAAgmiYf5ygAAgnFYf43gAAgnsYf3-gAAgoXYf3FgAAgpBYf2MgAAgprYf1TgAAgqUYf0XgAAgq6YfzZgAAgrcYfyZgAAgr7Y" ..
    "fxXgAAgsWYfwUgAAgstYfvQgAAgtAYfuLgAAgtQYftFgAAgtcYfr-gAAgtkYfq4gAAgtoYfpxgAAgtoYfoqgAAgtjYfnkgAAgtbY" ..
    "fmdgAAgtUYflXgAAgtLYfkQgAAgtEYfjJgAAgtBYfiDgAAgtDYfg8gAAgtJYff2gAAgtTYfewgAAgthYfdrgAAgtxYfcngAAguDY" ..
    "fbigAAguWYfaegAAguoYfZZgAAgu7YfYVgAAgvNYfXQgAAgvfYfWMgAAgvxYfVHgAAgwEYfUDgAAgwXYfS_gAAgwqYfR6gAAgw7Y" ..
    "fQ1gAAgxLYfPwgAAgxZYfOqgAAgxlYfNjgAAgxtYfMdgAAgxyYfLWgAAgxzYfKPgAAgxyYfJIgAAgxtYfICgAAgxlYfG8gAAgxaY" ..
    "fF2gAAgxMYfExgAAgw7YfDtgAAgwnYfCqgAAgwQYfBogAAgv2YfAogAAgvZYe_ogAAgu5Ye-qgAAguXYe9ugAAgtyYe8zgAAgtKY" ..
    "e77gAAgsfYe7EgAAgrzYe6PgAAgrDYe5cgAAgqSYe4sgAAgpeYe3-gAAgooYe3SgAAgnwYe2pgAAgm2Ye2DgAAgl7Ye1fgAAgk9Y" ..
    "e0-gAAgj_Ye0ggAAgi_Ye0EgAAgh9YezsgAAgg7YezWgAAgf3YezEgAAgezYey0f_-gduYeyof_-gcoYeyfgABgbiYeyZgAKgabY" ..
    "eyVgAWgZUYeyWgAjgYNYeyZgAygXGYeyfgBCgWAYeyogBSgU6Yey1gBggT0YezFgBugSvYezYgB8gRqYeztgCKgQnYe0GgCYgPlY" ..
    "e0igCmgOjYe1AgC0gNjYe1igDCgMlYe2GgDQgLoYe2sgDegKsYe3WgDrgJzYe4BgD5gI7Ye4wgEHgIFYe5ggEVgHRYe6TgEjgGgY" ..
    "e7IgExgFxYe7_gE_gFEYe84gFNgEaYe9ygFbgDyYe-vgFpgDNYe_tgF3gCrYfAsgGFgCLYfBtgGTgBvYfCwgGjgBVYfDzgGzgA_Y",
    "",
    "" },
  [16] = { "lap", 300, 300, 300,
    "gXcf_Ygj8YgXcf_ogiwYgXcf_3ghjYgXcgAHggXYgXcgAXgfKYgXcgAmgd-YgXcgA2gcyYgXcgBGgblYgXcgBUgaZYgXcgBcgZNY" ..
    "gXcgBcgYAYgXcgBagW0YgXcgBbgVnYgXcgBegUbYgXcgBigTPYgXcgBogSCYgXcgBwgQ2YgXcgB6gPqYgXcgCIgOdYgXcgCagNRY" ..
    "gXcgCpgMEYgXcgCvgK4YgXcgCvgJsYgXcgCqgIfYgXcgCegHTYgXcgCNgGHYgXcgB8gE6YgXdgBsgDuYgXegBcgChYgXbgBNgBVY" ..
    "gXWgA-gAJYgXOgAwf-9YgXAgAhf9yYgWrgASf8oYgWSgAEf7gYgVzf_7f6bYgVPf_4f5XYgUnf_5f4WYgT6f_7f3ZYgTIf_7f2fY" ..
    "gSSf_7f1oYgRZf_7f02YgQcf_8f0IYgPcf_8fzeYgOZf_8fy6YgNUf_3fyaYgMMf_vfx_YgLDf_ofxqYgJ4f_mfxbYgIsf_mfxRY" ..
    "gHgf_nfxMYgGUf_nfxIYgFHf_nfxIYgD7f_nfxKYgCvf_nfxKYgBif_nfxKYgAWf_nfxKYf_Jf_nfxKYf99f_nfxKYf8xf_nfxKY" ..
    "f7kf_ofxKYf6Yf_qfxKYf5Mf_pfxKYf3_f_ffxKYf2zf_PfxKYf1mf-9fxKYf0af-ufxKYfzOf-ffxKYfyBf-QfxKYfw1f-BfxKY" ..
    "fvpf9xfxKYfucf9ifxKYftQf9TfxKYfsDf9EfxKYfq3f81fxKYfprf8mfxKYfoef8WfxKYfnSf8HfxKYfmFf74fxKYfk5f7pfxKY" ..
    "fjtf7afxKYfigf7KfxKYfhUf67fxKYfgIf6sfxKYfe7f6dfxKYfdvf6OfxKYfcif5_fxKYfbWf5vfxKYfaKf5gfxKYfY9f5RfxKY" ..
    "fXxf5AfxKYfWlf4vfxKYfVYf4kfxKYfUMf4ifxKYfS_f4kfxKYfRzf4lfxKYfQnf4lfxKYfPaf4lfxKYfOOf4lfxKYfNCf4lfxJY" ..
    "fL1f4lfxIYfKpf4lfxLYfJdf4lfxQYfIRf4lfxYYfHGf4lfxmYfF8f4lfx7YfE0f4lfyUYfDuf4lfyzYfCrf4kfzXYfBqf4kfz_Y" ..
    "fAtf4nf0tYe_yf4rf1eYe-8f4xf2UYe-Kf48f3NYe9cf5Kf4KYe8yf5Zf5KYe8Nf5of6NYe7uf54f7TYe7Tf6If8aYe6-f6Yf9jY" ..
    "e6uf6nf-uYe6kf63f_6Ye6ff7GgBGYe6ff7WgCSYe6lf7mgDeYe6xf71gEqYe7Cf8FgF0Ye7Zf8UgG9Ye70f8igIFYe8Vf8wgJKY" ..
    "e87f8-gKMYe9lf9OgLLYe-Uf9egMIYe_Hf9tgNAYe__f99gN1YfA5f-MgOlYfB4f-cgPSYfC5f-sgP5YfD9f-8gQcYfFEf_LgQ5Y" ..
    "fGMf_agRSYfHWf_mgRlYfIhf_rgRyYfJtf_sgR6YfK5f_sgR-YfMGf_sgSAYfNSf_sgR_YfOef_sgR-YfPrf_ugR-YfQ3f_wgR-Y" ..
    "fSDf_xgR-YfTQf_xgR-YfUcf_xgR-YfVpf_xgR-YfW1f_xgR-YfYBf_xgR-YfZOf_xgR-Yfaaf_xgR-Yfbmf_xgR-Yfczf_xgR-Y" ..
    "fd_f_xgR-YffMf_xgR-YfgYf_xgR-Yfhkf_xgR-Yfixf_xgR-Yfj9f_xgR9YflJf_xgR8YfmWf_xgR-Yfnif_xgSEYfouf_xgSLY" ..
    "fp5f_xgSZYfrDf_wgStYfsLf_wgTGYftRf_xgTkYfuVf_2gUHYfvWf_-gUvYfwUgAEgVcYfxOgAGgWNYfyFgAGgXCYfy4gAFgX7Y" ..
    "fzmgAFgY4Yf0QgAGgZ4Yf01gAGga7Yf1VgACgcAYf1wf_6gdHYf2Gf_zgeQYf2Wf_xgfbYf2gf_zggnYf2mf_0ghzYf2pf_sgi_Y" ..
    "f2qf_dgkMYf2pf_MglYYf2of-7gmkYf2of-sgnxYf2of-dgo9Yf2of-OgqJYf2nf9-grWYf2mf9vgsiYf2nf9ggtvYf2rf9Qgu7Y" ..
    "f2xf9BgwHYf28f8xgxTYf3Of8hgydYf3lf8RgzmYf4Bf8Cg0tYf4if70g1xYf5If7mg2zYf5zf7Yg3zYf6jf7Hg4vYf7Wf62g5nY" ..
    "f8Of6rg6bYf9Jf6ng7MYf-Hf6ng74Yf_Jf6ng8fYgANf6ng9BYgBUf6ng9eYgCcf6ng92YgDmf6ng-JYgEyf6ng-WYgF9f6ng-dY" ..
    "gHKf6ng-gYgIWf6ng-cYgJif6ng-UYgKtf6ng-FYgL3f6ng9xYgM_f6ng9YYgOFf6ng86YgPJf6ng8XYgQKf6lg7vYgRIf6kg7CY" ..
    "gSCf6ng6RYgS5f60g5cYgTrf7Gg4jYgUaf7Wg3mYgVEf7kg2mYgVpf7yg1jYgWJf8Ag0eYgWkf8PgzXYgW6f8fgyOYgXLf8vgxDY" ..
    "gXUf8_gv3YgXaf9OgurYgXdf9egtfYgXdf9ugsTYgXcf9-grGYgXcf-Ngp6YgXcf-agouYgXcf-pgnhYgXcf-4gmVYgXcf_IglIY",
    "",
    "" },
  [17] = { "lap", 300, 300, 300,
    "gXcgMggu4YgXdgMggtsYgXdgMggsgYgXcgMggrUYgXcgMggqJYgXcgMggo9YgXcgMggnxYgXcgMggmlYgXcgMgglZYgXcgMggkNY" ..
    "gXcgMggjBYgXcgMggh1YgXcgMgggqYgXcgMfgfeYgXcgMfgeSYgXcgMhgdGYgXcgMlgb6YgXcgMrgauYgXcgMwgZiYgXcgMwgYWY" ..
    "gXcgMwgXLYgXcgM2gV_YgXcgNEgUzYgXcgNVgTnYgXcgNlgSbYgXcgN0gRPYgXcgOEgQDYgXcgOTgO4YgXcgOigNsYgXcgOxgMgY" ..
    "gXcgPAgLUYgXcgPPgKIYgXcgPfgI8YgXcgPugHwYgXcgP9gGkYgXcgQMgFZYgXcgQbgENYgXcgQqgDBYgXcgQ6gB1YgXcgRJgApY" ..
    "gXcgRYf_dYgXcgRnf-RYgXcgR2f9FYgXcgSFf76YgXcgSVf6uYgXcgSkf5iYgXdgSzf4WYgXdgTCf3KYgXagTRf1-YgXWgTgf0zY" ..
    "gXOgTvfznYgXAgT_fycYgWugUOfxTYgWYgUdfwKYgV-gUsfvDYgVggU7ft9YgU-gVKfs6YgUXgVZfr4YgTtgVofq5YgTAgV3fp8Y" ..
    "gSPgWGfpDYgRagWVfoMYgQjgWkfnYYgPogWzfmoYgOrgXCfl7YgNsgXRflRYgMqgXgfksYgLmgXvfkKYgKggX-fjtYgJYgYOfjTY" ..
    "gIPgYffi-YgHGgYwfitYgF7gZAfigYgEvgZPfiYYgDkgZefiUYgCYgZtfiVYgBMgZ8fiaYgABgaLfijYf-2gaafixYf9tgapfjDY" ..
    "f8kga4fjaYf7dgbHfj1Yf6YgbWfkUYf5Ugblfk2Yf4Rgb0flaYf3QgcDfmAYf2PgcSfmnYf1NgcifnNYf0LgcxfnzYfzKgdAfoZY" ..
    "fyIgdPfo_YfxGgdefplYfwFgdufqLYfvDgd-fqxYfuBgePfrXYfs_gecfr9Yfr-geifsiYfq8gejftIYfp6gefftuYfo5geVfuUY" ..
    "fn3geEfu6Yfm1gdzfvgYflzgdkfwGYfkygdVfwsYfjwgdFfxSYfiugc2fx4YfhtgcnfyeYfgrgcYfzEYffpgcJfzqYfeogb6f0QY" ..
    "fdmgbqf02Yfckgbbf1cYfbigbMf2CYfahga9f2nYfZfgauf3NYfYdgaef3zYfXcgaPf4ZYfWagaAf4_YfVYgZxf5lYfUWgZif6LY" ..
    "fTVgZTf6xYfSTgZDf7XYfRRgY0f79YfQQgYlf8jYfPOgYWf9JYfOMgYHf9vYfNKgX4f-VYfMJgXof-6YfLHgXZf_gYfKFgXKgAGY" ..
    "fJDgW7gArYfICgWsgBTYfHDgWdgB8YfGFgWOgCoYfFJgV_gDXYfERgVwgEKYfDdgVhgFBYfCrgVRgF6YfB9gVCgG2YfBSgUzgH1Y" ..
    "fArgUkgI2YfAIgUVgJ6Ye_pgUHgK_Ye_OgT3gMGYe-3gTmgNOYe-lgTVgOYYe-XgTFgPiYe-NgS2gQtYe-IgSngR5Ye-HgSYgTFY" ..
    "e-KgSJgURYe-SgR6gVcYe-egRrgWnYe-vgRcgXxYe_DgRNgY6Ye_cgQ-gaCYe_6gQugbIYfAbgQfgcMYfBAgQQgdOYfBpgQBgeOY" ..
    "fCWgPygfLYfDGgPjggGYfD5gPUgg9YfEwgPFghyYfFqgO2gikYfGngOngjRYfHmgOYgj7YfImgOJgkjYfJngN6glKYfKpgNrglvY" ..
    "fLrgNbgmUYfMtgNMgm6YfNvgM9gngYfOwgMugoGYfPygMfgosYfQ0gMQgpSYfR2gMAgp4YfS3gLxgqeYfT5gLigrEYfU7gLTgrqY" ..
    "fV8gLEgsQYfW-gK1gs2YfYAgKlgtcYfZBgKWguCYfaDgKHgunYfbFgJ4gvNYfcHgJpgvzYfdIgJagwZYfeKgJKgw_YffMgI7gxlY" ..
    "fgNgIsgyLYfhPgIdgyxYfiRgIOgzXYfjSgH-gz9YfkUgHvg0jYflWgHgg1JYfmYgHRg1vYfnZgHBg2VYfobgGxg27YfpdgGjg3hY" ..
    "fqegGXg4HYfrggGOg4sYfsigGHg5SYftkgGEg54YfulgGFg6eYfvngGGg7EYfwpgGGg7qYfxqgGGg8QYfysgGGg82YfzugGGg9cY" ..
    "f0vgGGg-CYf1xgGGg-oYf2zgGGg_OYf30gGGg_1Yf42gGGhAaYf56gGGhA9Yf6-gGGhBeYf8EgGGhB7Yf9MgGFhCTYf-VgGDhCnY" ..
    "f_fgGFhC3YgAqgGQhDDYgB2gGhhDJYgDBgGyhDMYgENgHBhDKYgFZgHQhDEYgGkgHfhC5YgHugHuhCqYgI4gH9hCXYgKAgIMhB_Y" ..
    "gLGgIbhBkYgMLgIqhBEYgNOgI5hAgYgOPgJIg_5YgPNgJXg_NYgQJgJmg-eYgRCgJ1g9sYgR3gKEg82YgSqgKTg7-YgTZgKig7DY" ..
    "gUFgKxg6FYgUtgLBg5EYgVRgLRg4BYgVxgLig29YgWNgLzg12YgWlgMEg0uYgW5gMUgzlYgXIgMggybYgXTgMjgxPYgXYgMigwEY",
    "",
    "" },
  [20] = { "lap", 300, 300, 300,
    "hEwf-1fogYhEOf_DfniYhDqf_RfmkYhDFf_gflnYhCif_ufkqYhB_f_8fjtYhBbgALfivYhA4gAafhyYhAUgAqfg0Yg_xgA4ff3Y" ..
    "g_NgA_fe6Yg-qgA_fd8Yg-HgA9fc_Yg9jgA7fcBYg9AgA5fbEYg8cgA1faHYg75gAxfZJYg7VgAsfYMYg6ygAmfXOYg6PgAjfWRY" ..
    "g5rgAifVUYg5IgAifUWYg4kgAjfTZYg4BgAjfScYg3dgAjfReYg26gAjfQhYg2WgAjfPjYg1zgAjfOmYg1PgAjfNpYg0sgAjfMrY" ..
    "g0JgAjfLuYgzlgAjfKwYgzCgAjfJzYgyegAjfI1Ygx7gAjfH4YgxXgAjfG7Ygw0gAjfF9YgwRgAjfFAYgvtgAjfECYgvKgAjfDFY" ..
    "gumgAjfCIYguDgAjfBKYgtfgAjfANYgs8gAje_QYgsYgAje-SYgr1gAje9VYgrRgAje8XYgqugAje7aYgqLgAje6dYgpngAje5fY" ..
    "gpEgAje4iYgohgAje3kYgn-gAie2mYgnagAie1pYgm1gAke0tYgmPgAnezxYglngAsey2Ygk8gA0ex-YgkPgBAexHYgjfgBPewTY" ..
    "gitgBeevhYgh5gBueuxYghCgB-euEYggKgCKetZYgfQgCPeswYgeUgCPesKYgdWgCMernYgcXgCMerGYgbXgCMeqpYgaVgCMeqOY" ..
    "gZTgCMep2YgYPgCMephYgXKgCMepPYgWFgCMepBYgU_gCNeo1YgT5gCPeotYgSygCReonYgRrgCReolYgQkgCReomYgPegCReoqY" ..
    "gOXgCReoxYgNRgCReo7YgMLgCRepIYgLGgCRepYYgKCgCTepsYgI_gCUeqCYgH9gCQeqbYgG8gCEeq4YgF8gB0erXYgE-gBler5Y" ..
    "gEBgBWeseYgDGgBHetFYgCNgA6etvYgBWgAxeubYgAggAtevKYf_tgAnev7Yf-8gAdewuYf-OgAQexkYf9hgABeybYf84f_yezVY" ..
    "f8Rf_ke0QYf7sf_We1MYf7Kf_Ie2LYf6sf-6e3LYf6Qf-se4MYf53f-ee5OYf5gf-Qe6RYf5Nf-Ce7WYf49f91e8bYf4wf9ne9gY" ..
    "f4mf9Ze-mYf4ff9Le_tYf4bf89fA0Yf4af8vfB7Yf4df8hfDBYf4jf8TfEIYf4sf8FfFOYf43f73fGUYf5Gf7pfHaYf5Yf7afIeY" ..
    "f5uf7KfJiYf6Gf66fKlYf6hf6sfLmYf6_f6efMmYf7gf6QfNlYf8Bf6CfOjYf8lf50fPhYf9Jf5mfQeYf9tf5XfRbYf-Qf5HfSYY" ..
    "f-zf46fTWYf_Xf42fUTYf_6f43fVRYgAef45fWOYgBCf45fXLYgBlf45fYIYgCHf45fZHYgCof45faFYgDHf45fbGYgDhf45fcHY" ..
    "gD3f45fdLYgEKf45fePYgEYf45ffUYgEif45fgbYgEtf45fhhYgE3f44finYgFDf44fjtYgFSf45fkyYgFmf49fl2YgF-f5Dfm5Y" ..
    "gGaf5Lfn6YgG4f5Yfo6YgHbf5ofp4YgIAf52fq0YgIpf59fruYgJVf59fslYgKFf57ftaYgK3f56fuMYgLsf56fu7YgMkf56fvnY" ..
    "gNbf56fwTYgOTf56fw_YgPKf56fxsYgP9f56fycYgQuf56fzQYgRcf56f0GYgSHf56f0-YgSuf56f15YgTTf56f21YgT3f56f3zY" ..
    "gUaf56f4wYgU9f56f5uYgVhf56f6rYgWEf56f7pYgWof56f8mYgXLf56f9jYgXvf59f-hYgYSf6Hf_eYgY1f6WgAcYgZZf6mgBZY" ..
    "gZ_f61gCVYgamf7FgDQYgbPf7RgEKYgb7f7YgFBYgcqf7agF3Ygdaf7XgGqYgeOf7QgHbYgfDf7BgIKYgf6f6wgI2Yggzf6lgJgY" ..
    "ghuf6ggKHYgirf6egKsYgjpf6dgLOYgkpf6cgLtYglqf6dgMJYgmtf6dgMiYgnwf6dgM4Ygo0f6egNMYgp5f6egNcYgq_f6bgNqY" ..
    "gsFf6XgN0YgtLf6SgN7YguSf6MgN-YgvZf6DgN_Ygwgf56gN9Ygxmf51gN3Ygytf5zgNvYgzzf50gNjYg04f51gNUYg19f51gNCY" ..
    "g3Af51gMtYg4Df51gMVYg5Ff51gL6Yg6Ff51gLdYg7Ef51gK8Yg8Cf51gKZYg89f51gJzYg93f51gJKYg-wf51gIfYg_mf51gHxY" ..
    "hAaf51gHBYhBMf51gGPYhB8f51gFbYhCpf51gEkYhDUf51gDsYhD9f50gCyYhEjf5ygB2YhFGf5zgA4YhFmf56f_5YhGDf6If-5Y" ..
    "hGef6Yf93YhG2f6nf80YhHKf60f7wYhHcf7Cf6sYhHrf7Rf5mYhH2f7gf4hYhH_f7wf3aYhIEf7_f2TYhIGf8Of1NYhIFf8cf0GY" ..
    "hIBf8pfy_YhH6f83fx4YhHvf9FfwyYhHif9TfvtYhHRf9hfuoYhG-f9vftkYhGnf99fsgYhGOf-LfreYhFxf-ZfqeYhFRf-nfpeY",
    "",
    "" },
  [21] = { "lap", 300, 300, 300,
    "geegCvgO2YgeegC-gNqYgeegDOgMdYgeegDegLRYgeegDtgKEYgeegD9gI4YgeegENgHsYgeegEcgGfYgeegEsgFTYgeegE8gEHY" ..
    "geegFMgC6YgeegFbgBuYgeegFqgAhYgeegF4f_VYgeegGFf-JYgeegGVf88YgeegGnf7wYgeegG1f6kYgeegG8f5XYgeegG9f4LY" ..
    "geegG5f2-YgeegGuf1yYgeegGcf0mYgeegGMfzZYgeegF9fyNYgeegFwfxBYgeegFofv0YgedgFlfuoYgecgFnftbYgefgFofsPY" ..
    "gekgFofrDYgesgFofp3Yge6gFofosYgfPgFqfniYgfogFrfmaYggHgFoflVYggrgFcfkRYghTgFNfjQYgiAgE8fiTYgiygEsfhZY" ..
    "gjogEbfgiYgkhgELffwYglegD8ffCYgmegDufeYYgnhgDffd0YgomgDQfdUYgpugC_fc5Ygq3gCvfckYgsCgCgfcVYgtOgCRfcLY" ..
    "guagCDfcGYgvmgB0fcCYgwzgBkfcCYgx_gBVfcEYgzLgBGfcEYg0YgA3fcEYg1kgArfcEYg2xgAlfcEYg39gAmfcEYg5JgAofcEY" ..
    "g6WgAofcEYg7igAofcEYg8ugAofcEYg97gAofcEYg_HgAofcEYhAUgAofcEYhBggAofcEYhCsgAofcEYhD5gAofcEYhFFgAofcEY" ..
    "hGRgAofcEYhHegAofcEYhIqgAofcEYhJ3gAofcEYhLDgAofcEYhMPgAofcEYhNcgAofcEYhOogAofcEYhP1gAofcEYhRBgAofcEY" ..
    "hSNgAofcEYhTagAofcEYhUmgAofcEYhVygAofcEYhW_gAofcEYhYLgAofcEYhZYgAofcEYhakgAofcEYhbwgAofcEYhc9gAofcEY" ..
    "heJgAofcEYhfVgAofcEYhgigAofcEYhhugAofcEYhi7gAofcEYhkHgAofcEYhlTgAofcEYhmggAofcEYhnsgAofcEYho4gAofcDY" ..
    "hqFgAofcCYhrRgAofcFYhsdgAofcKYhtpgAofcSYhu0gAofcgYhv-gAofc1YhxGgAofdOYhyMgAofdtYhzPgAofeRYh0QgAofe5Y" ..
    "h1NgAoffnYh2IgAofgYYh2-gAofhOYh3wgAofiHYh4egAofjEYh5IgAofkEYh5tgAoflHYh6MgAofmNYh6ngAofnUYh68gAofodY" ..
    "h7MgAofpoYh7WgAofq0Yh7bgAofsAYh7bgAoftMYh7VgAofuYYh7JgAofvkYh64gAofwuYh6hgAofx3Yh6GgAofy_Yh5lgAof0EY" ..
    "h4_gAof1GYh4VgAof2FYh3mgAof3CYh2zgAof36Yh17gAof4vYh1BgAof5fYh0CgAof6MYhzBgAof6zYhx9gAof7WYhw2gAof7zY" ..
    "hvugAof8MYhukgAof8fYhtZgAof8sYhsNgAof80YhrBgAof84Yhp0gAof86YhoogAof85YhncgAof84YhmPgAof84YhlDgAof84Y" ..
    "hj3gAof84YhiqgAof84YhhegAof84YhgRgAof84YhfFgAof84Yhd5gAof84YhcsgAof84YhbggAof84YhaUgAof84YhZHgAof84Y" ..
    "hX7gAof84YhWugAof84YhVigAof84YhUWgAof84YhTJgAof84YhR9gAof83YhQxgAof82YhPkgAof84YhOYgAof8-YhNMgAof9FY" ..
    "hMBgAof9TYhK3gAof9nYhJvgAof-AYhIpgAof-eYhHlgAof_BYhGkgAof_pYhFmgAogAWYhEsgAogBHYhD1gAogB8YhDCgAogC1Y" ..
    "hCUgAogDyYhBqgAogEyYhBFgAogF1YhAlgAogG6YhAKgAogIBYg_0gAogJKYg_kgAogKVYg_agAogLhYg_UgAogMtYg_RgAogN5Y" ..
    "g_QgAogPGYg_RgAogQSYg_SgAogReYg_SgAogSrYg_SgAogT3Yg_SgAogVDYg_TgAogWQYg_UgAogXcYg_TgAogYpYg_PgAogZ1Y" ..
    "g_JgAogbBYg--gAogcNYg-sgAogdXYg-VgAogegYg95gAogfnYg9YgAoggrYg8ygAoghtYg8HgAogitYg7XgAogjpYg6kgAogkhY" ..
    "g5sgAoglVYg4xgAogmGYg3zgAogmyYg2xgAognZYg1tgAogn7Yg0mgAogoYYgzegAogowYgyUgAogpDYgxIgAogpQYgv9gAogpXY" ..
    "guwgAogpaYgtkgAogpWYgsYgAogpOYgrNgAogo_YgqDgAogorYgo7gAogoSYgn1gAogn0YgmxgAognRYglwgAogmpYgkygAogl8Y" ..
    "gj4gAoglLYgjBgAogkWYgiPgAogjdYghggAogigYgg2gAoghgYggRgAoggdYgfxgAogfYYgfWgAogeRYgfAgAogdIYgevgAogb9Y" ..
    "gemgAogaxYgeggAqgZlYgedgAzgYZYgedgBDgXNYgeegBVgWAYgeegBlgU0YgeegB1gToYgeegCFgSbYgeegCTgRPYgeegChgQCY",
    "",
    "" },
  [22] = { "lap", 300, 300, 300,
    "hD-gIwf0SYhCygIvf0RYhBmgIvf0RYhAagIwf0SYg_PgIwf0SYg-DgIxf0SYg83gIwf0SYg7rgItf0SYg6fgIpf0SYg5TgImf0SY" ..
    "g4HgIlf0SYg27gImf0SYg1wgImf0SYg0kgImf0SYgzYgImf0SYgyMgImf0SYgxAgImf0SYgv0gImf0SYguogImf0SYgtcgImf0SY" ..
    "gsRgImf0SYgrFgImf0SYgp5gImf0SYgotgImf0SYgnhgImf0SYgmVgIkf0SYglJgIjf0SYgj-gIpf0SYgiygI3f0SYghmgJIf0SY" ..
    "ggagJYf0SYgfOgJnf0SYgeCgJ3f0SYgc2gKGf0SYgbqgKVf0SYgafgKkf0SYgZTgK0f0SYgYHgLFf0SYgW7gLUf0SYgVvgLdf0SY" ..
    "gUjgLef0SYgTXgLcf0SYgSLgLYf0SYgRAgLQf0SYgP0gLIf0SYgOogLFf0SYgNcgLFf0RYgMQgLGf0RYgLEgLGf0UYgJ5gLGf0YY" ..
    "gItgLGf0gYgHigLGf0uYgGZgLGf1AYgFQgLGf1WYgEJgLGf1wYgDDgLGf2OYgCAgLGf2wYgA-gLGf3XYf__gLGf4BYf_CgLGf4uY" ..
    "f-JgLGf5fYf9SgLGf6UYf8egLGf7LYf7ugLHf8GYf7BgLJf9DYf6XgLIf-CYf5ygLAf_EYf5QgKwgAIYf4zgKfgBOYf4ZgKQgCWY" ..
    "f4EgKBgDfYf3zgJygEoYf3mgJjgFzYf3egJUgG_Yf3agJEgIKYf3bgI1gJWYf3ggImgKiYf3pgIXgLtYf33gIIgM4Yf4JgH5gOBY" ..
    "f4ggHqgPKYf47gHbgQRYf5agHMgRWYf58gG9gSaYf6ggGugTdYf7GgGfgUeYf7tgGQgVfYf8TgGAgWhYf85gFxgXjYf9fgFigYkY" ..
    "f-FgFTgZmYf-rgFEgaoYf_RgE0gbpYf_3gElgcrYgAdgEWgdtYgBDgEHgevYgBogD4gfwYgCOgDpggyYgC0gDZgh0YgDagDKgi1Y" ..
    "gEAgC7gj3YgEmgCsgk5YgFMgCdgl7YgFygCOgm8YgGYgB-gn-YgG-gBvgpAYgHkgBggqBYgIKgBRgrDYgIwgBCgsFYgJWgAzgtGY" ..
    "gJ8gAjguIYgKigAUgvKYgLIgAFgwMYgLtf_2gxNYgMTf_ngyPYgM5f_XgzRYgNff_Ig0SYgOFf-5g1UYgOrf-qg2WYgPRf-bg3YY" ..
    "gP3f-Mg4ZYgQdf98g5bYgRDf9tg6dYgRpf9eg7eYgSPf9Pg8gYgS1f9Ag9iYgTbf8xg-kYgUAf8hg_lYgUmf8ShAnYgVMf8DhBpY" ..
    "gVxf70hCrYgWZf7lhDsYgXCf7WhErYgXuf7HhFpYgYdf64hGlYgZQf6phHdYgaHf6ahIRYgbAf6KhJDYgb8f57hJxYgc7f5shKcY" ..
    "gd8f5dhLDYgfAf5OhLmYggFf4_hMFYghMf4whMgYgiUf4ghM3Ygjef4RhNJYgkof4EhNXYglzf34hNhYgm_f3uhNmYgoLf3ohNnY" ..
    "gpXf3nhNkYgqif3ohNcYgrtf3phNQYgs3f3phM_YguAf3phMrYgvIf3phMSYgwOf3phL0YgxSf3phLTYgyUf3phKuYgzUf3phKFY" ..
    "g0Rf3phJYYg1Mf3phIoYg2Df3phH1Yg24f3phG-Yg3qf3phGEYg4Xf3nhFHYg5Bf3mhEIYg5pf3shDIYg6Qf36hCHYg61f4MhBFY" ..
    "g7af4chADYg8Af4rg_BYg8mf46g9_Yg9Mf5Jg8-Yg9yf5Yg78Yg-Yf5ng66Yg--f53g54Yg_kf6Gg43YhAKf6Vg31YhAwf6kg2zY" ..
    "hBWf6zg1yYhB8f7Cg0wYhCif7SgzuYhDIf7hgytYhDtf7wgxrYhETf7_gwpYhE5f8OgvnYhFff8dgumYhGFf8tgtkYhGrf88gsiY" ..
    "hHRf9LgrhYhH3f9agqfYhIdf9pgpdYhJDf95gocYhJpf-IgnaYhKPf-XgmYYhK1f-mglWYhLbf-1gkVYhMBf_EgjTYhMnf_UgiRY" ..
    "hNNf_jghQYhNyf_yggOYhOYgABgfMYhO-gAQgeKYhPkgAfgdJYhQKgAvgcHYhQwgA-gbFYhRWgBNgaEYhR8gBcgZCYhSigBrgYAY" ..
    "hTIgB7gW_YhTugCKgV9YhUUgCZgU7YhU7gCogT6YhVggC3gS4YhWDgDGgR0YhWkgDVgQwYhXBgDkgPqYhXZgDzgOiYhXtgECgNZY" ..
    "hX9gESgMPYhYJgEhgLEYhYPgEwgJ4YhYSgE_gItYhYQgFOgHhYhYKgFcgGVYhX_gFsgFKYhXwgF8gEAYhXdgGNgC2YhXFgGegBuY" ..
    "hWqgGtgAoYhWKgG8f_jYhVmgHLf-gYhU_gHaf9fYhUTgHpf8hYhTkgH4f7lYhSygIHf6sYhR8gIWf53YhREgIlf5EYhQJgI2f4VY" ..
    "hPLgJHf3pYhOKgJTf3BYhNHgJXf2dYhMDgJWf19YhK8gJTf1hYhJ0gJPf1JYhIrgJKf01YhHhgJEf0mYhGVgI9f0bYhFKgI1f0WY",
    "",
    "" },
  [25] = { "lap", 300, 300, 300,
    "gBsgHRf3MYgB9gHRf2HYgCQgHRf1CYgCjgHRfz-YgC1gHRfy6YgDIgHRfx1YgDagHRfwxYgDsgHSfvsYgD_gHTfuoYgERgHTftjY" ..
    "gEkgHNfsfYgE2gHCfraYgFIgG3fqWYgFbgGyfpRYgFtgGxfoNYgF_gGyfnIYgGSgGzfmEYgGkgGzfk_YgG2gGzfj7YgHIgGzfi2Y" ..
    "gHbgGzfhyYgHtgGzfguYgIAgGzffpYgISgGzfelYgIkgGzfdgYgI3gGzfccYgJJgGzfbXYgJbgGzfaTYgJugGzfZOYgKAgGyfYKY" ..
    "gKSgGwfXFYgKlgGwfWBYgK3gG4fU8YgLKgHIfT4YgLcgHYfSzYgLugHifRvYgMAgHlfQqYgMTgHkfPmYgMlgHffOhYgM3gHTfNdY" ..
    "gNKgHDfMYYgNcgGzfLUYgNvgGlfKQYgOBgGWfJLYgOTgGIfIHYgOmgF6fHCYgO4gFrfF-YgPLgFdfE5YgPdgFQfD1YgPvgFDfCwY" ..
    "gQBgE3fBsYgQTgEpfAnYgQlgEbe_jYgQ3gENe-eYgRMgD-e9aYgRhgDue8XYgR4gDfe7UYgSTgDPe6SYgSxgDBe5SYgTSgCze4TY" ..
    "gT1gCme3VYgUbgCYe2aYgVEgCKe1gYgVvgB8e0nYgWdgBuezxYgXNgBgey9YgX_gBSeyLYgYzgBEexbYgZqgA2ewuYgaigAoewDY" ..
    "gbdgAaevbYgcZgAMeu1YgdXf_-euSYgeWf_wetyYgfWf_ietVYggYf_Ues6Yghbf_GesjYgiff-4esOYgjjf-rer8Ygkpf-deruY" ..
    "glvf-NeriYgm1f98eraYgn8f9serVYgpDf9ierTYgqJf9derUYgrQf9cerZYgsXf9bergYgtdf9aerqYguif9ber4Ygvnf9besJY" ..
    "gwrf9bescYgxuf9beszYgyxf9betNYgzxf9betpYg0xf9beuJYg1vf9beurYg2sf9bevQYg3mf9bev3Yg4ff9bewhYg5Xf9bexOY" ..
    "g6Mf9bex9Yg6_f9beyuYg7vf9beziYg8ef9be0XYg9Kf9be1PYg9zf9be2IYg-af9be3EYg--f9be4BYg_gf9be4_Yg_-f9be5_Y" ..
    "hAaf9be7AYhAzf9be8DYhBJf9be9GYhBcf9be-KYhBsf9be_PYhB5f9bfAVYhCCf9bfBbYhCJf9bfCiYhCMf9bfDpYhCNf9bfEwY" ..
    "hCKf9bfF2YhCEf9bfG9YhB6f9bfIDYhBtf9bfJJYhBef9bfKOYhBOf9bfLTYhA8f9bfMYYhApf9bfNcYhAWf9bfOgYhAEf9bfPlY" ..
    "g_yf9bfQpYg_ff9bfRuYg_Nf9bfSyYg-7f9bfT3Yg-of9bfU7Yg-Vf9bfWAYg-Ef9bfXEYg91f9bfYKYg9of9bfZPYg9gf9bfaWY" ..
    "g9cf9bfbcYg9bf9bfcjYg9gf9bfdqYg9of9bfewYg9wf9bff3Yg94f9bfg9Yg9_f9bfiEYg-Cf9bfjLYg-Bf9bfkSYg97f9bflYY" ..
    "g9xf9bfmeYg9jf9bfnkYg9Sf9bfopYg89f9bfptYg8lf9bfqvYg8Jf9bfrwYg7pf9bfsvYg7Gf9bfttYg6ef9bfunYg50f9bfvhY" ..
    "g5Kf9bfwaYg4ff9bfxTYg32f9bfyMYg3Qf9bfzIYg2uf9bf0GYg2Qf9bf1GYg12f9bf2IYg1ff9bf3LYg1Kf9bf4PYg03f9bf5TY" ..
    "g0mf9bf6YYg0Uf9bf7dYg0Bf9bf8hYgzvf9bf9mYgzcf9bf-qYgzKf9bf_vYgy4f9bgAzYgymf9bgB4YgyUf9bgC8YgyBf9bgEBY" ..
    "gxsf9bgFEYgxWf9bgGIYgw9f9bgHKYgwhf9bgILYgwCf9bgJLYgvgf9bgKJYgu7f9bgLFYguTf9agMAYgtpf9agM5Ygs9f9bgNxY" ..
    "gsOf9dgOmYgrdf9fgPZYgqpf9lgQKYgp0f9xgQ4Ygo8f9_gRkYgoDf-PgSOYgnIf-dgS1YgmLf-rgTZYglNf-5gT7YgkNf_HgUZY" ..
    "gjMf_UgU1YgiJf_igVPYghGf_xgVlYggCgABgV4Yge9gARgWHYgd3gAggWUYgcxgAugWeYgbqgA8gWlYgajgBJgWpYgZcgBXgWpY" ..
    "gYWgBlgWnYgXPgBzgWhYgWJgCBgWYYgVDgCPgWLYgT-gCdgV8YgS5gCrgVqYgR1gC5gVVYgQzgDHgU9YgPxgDVgUiYgOxgDjgUEY" ..
    "gNygDxgTjYgM1gD_gS_YgL5gENgSZYgK_gEbgRwYgKHgEpgRFYgJRgE4gQXYgIdgFIgPnYgHrgFXgO1YgG7gFmgOAYgGOgF0gNKY" ..
    "gFkgGCgMRYgE8gGQgLWYgEWgGegKaYgDzgGsgJdYgDTgG6gIdYgC2gHJgHdYgCbgHZgGbYgCEgHkgFYYgBwgHpgEUYgBegHpgDQY" ..
    "gBQgHmgCKYgBEgHigBEYgA8gHbf_-YgA3gHUf-3YgA2gHQf9wYgA3gHQf8pYgA7gHRf7jYgBDgHRf6cYgBOgHRf5WYgBcgHRf4RY",
    "",
    "" },
  [26] = { "lap", 300, 300, 300,
    "icyf3Lf7gYicff3Lf6XYicLf3Lf5NYib3f3Lf4DYibjf3Lf25YibQf3Lf1wYia8f3Lf0mYiaof3LfzcYiaUf3LfySYiaAf3LfxJY" ..
    "iZtf3Lfv_YiZZf3Lfu1YiZFf3LftrYiYyf3LfshYiYef3LfrYYiYKf3LfqOYiX2f3LfpEYiXjf3Lfn6YiXPf3LfmxYiW7f3LflnY" ..
    "iWnf3LfkdYiWTf3LfjTYiWAf3LfiJYiVsf3LfhAYiVYf3Lff2YiVEf3LfesYiUwf3LfdiYiUef3LfcYYiULf3LfbOYiT0f3LfaFY" ..
    "iTcf3LfY9YiTAf3LfX2YiSff3LfWxYiR4f3LfVvYiRNf3LfUwYiQdf3LfT1YiPpf3LfS9YiOxf3LfSJYiN2f3LfRZYiM3f3LfQuY" ..
    "iL1f3LfQHYiKxf3LfPlYiJqf3LfPJYiIhf3LfOxYiHXf3LfOfYiGMf3LfOSYiFAf3LfOLYiDzf3LfOJYiCnf3LfOOYiBbf3LfOZY" ..
    "iAQf3LfOnYh_Gf3LfO3Yh98f3LfPLYh8zf3LfPgYh7pf3LfP0Yh6ff3LfQIYh5Vf3LfQcYh4Mf3LfQvYh3Cf3LfRDYh14f3LfRXY" ..
    "h0uf3LfRrYhzlf3LfR_Yhybf3LfSSYhxRf3LfSmYhwHf3LfS6Yhu9f3LfTOYht0f3LfThYhsqf3LfT1Yhrgf3LfUJYhqWf3LfUdY" ..
    "hpNf3LfUxYhoDf3LfVFYhm5f3LfVYYhlvf3LfVsYhkmf3LfWAYhjcf3LfWTYhiSf3LfWnYhhIf3LfW7Yhf-f3LfXPYhe1f3LfXiY" ..
    "hdrf3LfX2Yhchf3LfYKYhbXf3LfYeYhaOf3LfYyYhZEf3LfZGYhX6f3LfZZYhWwf3LfZtYhVmf3LfaBYhUdf3LfaUYhTTf3LfaoY" ..
    "hSJf3Lfa8YhQ_f3LfbQYhP2f3LfbjYhOsf3Lfb3YhNif3LfcLYhMYf3LfcfYhLOf3LfczYhKFf3LfdGYhI7f3LfdaYhHxf3LfdtY" ..
    "hGnf3LfeAYhFef3LfeWYhEVf3LfevYhDOf3LffKYhCKf3LffsYhBIf3JfgSYhAJf3Ifg-Yg_Nf3PfhtYg-Vf3cfihYg9hf3sfjZY" ..
    "g8yf38fkVYg8Gf4LflUYg7gf4bfmWYg6-f4rfnaYg6hf46fohYg6Kf5GfpqYg54f5Lfq0Yg5rf5Lfr_Yg5kf5IftLYg5if5FfuXY" ..
    "g5mf5AfvkYg5wf45fwvYg5_f4rfx6Yg6Tf4afzEYg6tf4Qf0MYg7Lf4Of1SYg7vf4Qf2VYg8Yf4Rf3WYg9Ff4Tf4TYg92f4Uf5OY" ..
    "g-sf4Nf6EYg_lf38f62YhAif3qf7kYhBif3ff8OYhCmf3af8yYhDrf3Wf9SYhEzf3Sf9tYhF8f3Of-CYhHHf3Lf-SYhISf3Kf-cY" ..
    "hJff3Lf-hYhKrf3Lf-gYhL3f3Lf-aYhNCf3Lf-NYhONf3Lf9-YhPXf3Lf9sYhQhf3Lf9XYhRqf3Lf9CYhS0f3Lf8vYhT-f3Lf8bY" ..
    "hVIf3Lf8HYhWRf3Lf7zYhXbf3Lf7fYhYlf3Lf7MYhZvf3Lf64Yha5f3Lf6kYhcCf3Lf6QYhdMf3Lf59YheWf3Lf5pYhfgf3Lf5VY" ..
    "hgpf3Lf5BYhhzf3Lf4tYhi9f3Lf4aYhkHf3Lf4GYhlRf3Lf3yYhmaf3Lf3dYhnkf3Lf3JYhouf3Lf23Yhp5f3Lf2oYhrEf3Lf2cY" ..
    "hsQf3Lf2WYhtdf3Lf2WYhupf3Lf2cYhv0f3Lf2nYhw_f3Lf23YhyIf3Lf3NYhzPf3Lf3oYh0Vf3Lf4JYh1Xf3Lf4uYh2Xf3Lf5YY" ..
    "h3Uf3Lf6HYh4Nf3Lf65Yh5Cf3Lf7wYh5zf3Lf8rYh6gf3Lf9pYh7If3Lf-pYh7rf3Lf_tYh8Hf3LgA0Yh8gf3LgB8Yh84f3LgDFY" ..
    "h9Mf3LgEPYh9ef3LgFZYh9yf3LgGjYh-Ff3LgHsYh-Zf3LgI2Yh-tf3LgKAYh_Af3LgLKYh_Tf3LgMUYh_of3LgNeYh__f3LgOmY" ..
    "iAYf3LgPuYiA3f3LgQ0YiBbf3LgR4YiCEf3LgS4YiCxf3LgT1YiDjf3LgUvYiEZf3LgVlYiFTf3LgWXYiGQf3LgXEYiHRf3LgXtY" ..
    "iIUf3LgYSYiJaf3LgYxYiKhf3LgZLYiLrf3LgZgYiM2f3LgZvYiOBf3LgZ5YiPOf3LgZ-YiQaf3LgZ8YiRmf3LgZ2YiSyf3LgZqY" ..
    "iT8f3LgZYYiVFf3LgZBYiWMf3LgYlYiXQf3LgYEYiYSf3LgXeYiZSf3LgWzYiaNf3LgWDYibGf3LgVQYib6f3LgUYYicqf3LgTdY" ..
    "idWf3LgSeYid9f3LgRdYiegf3LgQZYie9f3LgPSYifVf3LgOKYifnf3LgM_Yif0f3LgL0Yif8f3LgKoYif-f3LgJcYif7f3LgIQY" ..
    "ifxf3LgHEYifif3LgF5YifSf3LgEuYie-f3LgDlYiepf3LgCbYieVf3LgBRYieBf3LgAIYiduf3Lf--Yidaf3Lf90YidGf3Lf8qY",
    "",
    "" },
  [27] = { "lap", 300, 300, 300,
    "g24gAyghEYg4AgAxggvYg5KgAyggcYg6TgAyggJYg7dgAygf2Yg8mgAygfiYg9vgAygfOYg-4gAyge7YhACgAygenYhBLgAsgeTY" ..
    "hCUgAfgeAYhDegAOgdsYhEnf_-gdYYhFwf_vgdFYhG5f_ggcxYhIDf_QgceYhJMf_AgcKYhKVf-xgb2YhLff-kgbiYhMof-agbPY" ..
    "hNxf-Sga7YhO6f-MgaoYhQEf-HgaUYhRNf-EgaAYhSWf-DgZtYhTgf-CgZZYhUpf-DgZGYhVyf-DgYyYhW7f-DgYeYhYFf-DgYKY" ..
    "hZOf-DgX3YhaXf-DgXjYhbhf-DgXQYhcqf-DgW8Yhdzf-DgWoYhe8f-DgWVYhgGf-DgWBYhhPf-DgVtYhiYf-DgVaYhjif-DgVGY" ..
    "hkrf-DgUyYhl0f-DgUfYhm9f-DgULYhoHf-DgT3YhpQf-DgTkYhqZf-DgTQYhrif-DgS8Yhssf-DgSoYht2f-DgSYYhvAf-DgSIY" ..
    "hwLf-DgR9YhxWf-DgR2Yhyif-DgR0Yhzuf-DgR3Yh06f-DgR-Yh2Ff-DgSJYh3Pf-DgSZYh4Yf-EgStYh5gf-GgTFYh6mf-FgThY" ..
    "h7rf99gUCYh8tf9ugUmYh9uf9cgVOYh-sf9NgV6Yh_nf8-gWpYiAff8vgXcYiBVf8ggYSYiCHf8RgZLYiC1f8CgaHYiDgf7zgbFY" ..
    "iEIf7kgcGYiErf7VgdJYiFLf7GgeOYiFmf63gfVYiF-f6nggdYiGRf6YghmYiGff6JgixYiGqf56gj8YiGwf5rglIYiGxf5dgmTY" ..
    "iGvf5NgnfYiGnf49gorYiGaf4sgp1YiGKf4bgrAYiF5f4MgsKYiFlf38gtTYiFRf3ugucYiE9f3egvlYiEpf3PgwuYiEWf3Agx4Y" ..
    "iECf2xgzBYiDvf2ig0KYiDbf2Tg1UYiDHf2Cg2dYiC0f1xg3mYiCgf1kg4vYiCMf1eg55YiB5f1dg7CYiBlf1dg8LYiBRf1dg9VY" ..
    "iA-f1dg-eYiAqf1dg_nYiAWf1dhAwYiADf1dhB6Yh_vf1dhDDYh_cf1dhEMYh_If1dhFVYh-0f1dhGfYh-hf1dhHoYh-Nf1dhIxY" ..
    "h95f1dhJ7Yh9mf1dhLEYh9Sf1dhMNYh8-f1dhNWYh8rf1dhOgYh8Xf1dhPpYh8Ef1dhQyYh7wf1dhR8Yh7cf1dhTFYh7If1dhUOY" ..
    "h61f1dhVXYh6hf1dhWhYh6Of1dhXqYh56f1dhYzYh5mf1dhZ9Yh5Tf1dhbGYh4_f1dhcPYh4rf1dhdYYh4Yf1dheiYh4Ff1dhfrY" ..
    "h3yf1dhg1Yh3df1dhh9Yh3Ff1dhjGYh2rf1dhkNYh2Mf1dhlSYh1pf1dhmVYh1Df1dhnXYh0Yf1dhoWYhzqf1dhpSYhy4f1dhqLY" ..
    "hyEf1dhrCYhxMf1bhr1YhwRf1bhslYhvTf1fhtRYhuTf1pht6YhtRf12hufYhsNf2EhvAYhrHf2ShvdYhp_f2ihv2Yho2f2xhwKY" ..
    "hnsf3AhwbYhmhf3PhwnYhlVf3ehwuYhkKf3thwxYhi-f38hwwYhhyf4LhwqYhgnf4ahwgYhfcf4phwSYheTf45hv_YhdLf5IhvoY" ..
    "hcEf5XhvNYha_f5mhutYhZ8f51huKYhY7f6EhtjYhX8f6Ths4YhXBf6ihsJYhWIf6xhrXYhVQf7AhqjYhUaf7PhpuYhTlf7eho4Y" ..
    "hSvf7uhoCYhR6f79hnMYhREf8MhmXYhQOf8bhlhYhPZf8qhkrYhOjf85hj1YhNuf9JhjAYhM4f9YhiKYhMCf9nhhUYhLNf92hgfY" ..
    "hKXf-FhfpYhJif-Uhe0YhIsf-khd-YhH2f-zhdIYhHAf_ChcTYhGLf_RhbdYhFVf_ghaoYhEff_whZyYhDqf__hY8YhC0gARhYGY" ..
    "hB_gAfhXRYhBJgAmhWbYhATgAmhVlYg_egAjhUwYg-ogAjhT6Yg9ygAjhTEYg89gAjhSPYg8HgAjhRZYg7RgAjhQkYg6cgAjhPuY" ..
    "g5mgAjhO5Yg4wgAjhODYg37gAjhNNYg3FgAjhMXYg2QgAjhLiYg1agAjhKsYg0kgAkhJ2YgzvgAmhJBYgy5gAkhILYgyDgAbhHVY" ..
    "gxOgANhGgYgwYf_9hFqYgvif_thE1Ygusf_ahEAYgt3f_KhDKYgtEf_AhCSYgsSf-6hBYYgrkf-1hAcYgq6f-0g_dYgqUf-0g-bY" ..
    "gpxf-1g9YYgpTf-1g8SYgo4f-1g7LYgoif-1g6DYgoQf-1g45YgoDf-1g3uYgn6f-1g2jYgn1f-1g1XYgn0f-1g0LYgn5f-1gzAY" ..
    "goBf-1gx0YgoOf-1gwpYgoff-1gvgYgo1f-zguXYgpPf-ygtQYgpsf-1gsKYgqOf_AgrGYgq0f_RgqEYgrdf_hgpEYgsKf_wgoHY" ..
    "gs7gAAgnNYgtvgAPgmWYgumgAfgliYgvggAwgkxYgwdgA8gkEYgxcgBAgjaYgyegA-gi0YgzigA8giSYg0ogA5gh0Yg1vgA1ghbY",
    "",
    "" },
  [30] = { "lap", 300, 300, 300,
    "hLkgGQefQYhKfgGeefhYhJagGsef0YhIWgG7egHYhHSgHJegZYhGNgHXegsYhFJgHmeg-YhEEgH1ehQYhDAgIFehjYhB7gITeh1Y" ..
    "hA3gIaeiIYg_ygIdeiaYg-ugIbeisYg9pgIUei_Yg8lgIGejRYg7ggH2ejjYg6cgHnej2Yg5XgHYekIYg4TgHKekaYg3OgG8eksY" ..
    "g2KgGtek_Yg1GgGfelRYg0BgGRelkYgy9gGEel2Ygx4gF4emIYgw0gFuembYgvvgFremtYgurgFrem_YgtmgFtenSYgsigFtenkY" ..
    "grdgFten2YgqZgFteoJYgpUgFteobYgoQgFteouYgnLgFtepAYgmHgFtepSYglCgFtepkYgj-gFtep3Ygi5gFteqJYgh1gFteqbY" ..
    "ggwgFtequYgfsgFterAYgeogFrerTYgdjgFqerlYgcfgFser3YgbagF3esKYgaWgGIescYgZRgGXesvYgYNgGeetBYgXIgGgetTY" ..
    "gWEgGdetlYgU_gGVet3YgT7gGHeuJYgS2gF2eubYgRygFneuwYgQvgFZevFYgPsgFLevcYgOqgE9ev3YgNqgEuewVYgMrgEeew2Y" ..
    "gLtgETexZYgKygEQex_YgJ4gEReyoYgI_gETezTYgIJgETe0BYgHVgETe0xYgGjgETe1jYgFzgETe2XYgFGgETe3OYgEbgETe4GY" ..
    "gDzgETe5BYgDNgETe59YgCqgETe67YgCKgETe76YgBtgETe86YgBSgETe98YgA7gETe-_YgAmgETfADYgAUgETfBHYgAGgETfCNY" ..
    "f_6gETfDTYf_ygETfEZYf_tgETfFgYf_rgETfGnYf_sgETfHtYf_xgETfI0Yf_4gETfJ7YgACgEVfLBYgAQgEWfMGYgAhgETfNLY" ..
    "gA0gEJfOPYgBLgD6fPSYgBlgDqfQVYgCBgDcfRVYgChgDNfSVYgDDgC_fTTYgDogC0fUQYgEPgCrfVKYgE5gCkfWDYgFmgCffW7Y" ..
    "gGVgCefXwYgHGgCgfYjYgH6gCgfZTYgIvgCgfaCYgJngCgfauYgKggCcfbXYgLcgCSfb-YgMZgCEfciYgNXgB0fdEYgOXgBlfdiY" ..
    "gPYgBYfd-YgQbgBKfeXYgRegA8fetYgSigAuffAYgTngAgffQYgUtgASffdYgVzgAEffmYgW6f_2fftYgYBf_offwYgZIf_ZffxY" ..
    "gaOf_JffuYgbVf-5ffoYgcbf-rffeYgdhf-dffRYgemf-PffCYgfrf-BfeyYggwf9zfegYgh0f9lfeNYgi4f9Wfd6Ygj9f9IfdoY" ..
    "glBf86fdWYgmGf8sfdDYgnKf8efcxYgoPf8QfcfYgpTf8BfcMYgqYf7zfb5Ygrcf7lfboYgsif7YfbZYgtnf7LfbMYguuf69fbEY" ..
    "gv0f6ufbAYgw7f6ffa_YgyCf6RfbEYgzIf6DfbMYg0Pf54fbUYg1Vf5ufbcYg2cf5nfbjYg3jf5hfbmYg4qf5ffblYg5wf5gfbfY" ..
    "g62f5hfbVYg78f5hfbHYg9Bf5hfa2Yg-Ff5hfahYg_Hf5hfaJYhAIf5hfZtYhBHf5hfZNYhCFf5hfYqYhC_f5hfYCYhD5f5hfXYY" ..
    "hEyf5hfWuYhFrf5hfWDYhGkf5hfVaYhHgf5hfU0YhIef5hfUSYhJef5hfT0YhKgf5hfTaYhLjf5hfTDYhMnf5hfSuYhNrf5hfSbY" ..
    "hOwf5hfSKYhP1f5hfR4YhQ5f5hfRlYhR-f5hfRTYhTCf5hfRAYhUHf5hfQuYhVLf5hfQcYhWQf5hfQKYhXUf5hfP4YhYZf5hfPlY" ..
    "hZcf5hfPQYhagf5hfO6Yhbif5hfOhYhcjf5hfOFYhdjf5hfNmYhehf5hfNEYhfdf5hfMfYhgYf5hfL3YhhRf5hfLNYhiJf5hfKhY" ..
    "hi-f5ffJyYhjxf5efJBYhkif5hfINYhlQf5qfHYYhl8f54fGgYhmmf6GfFnYhnNf6UfEsYhnxf6ifDvYhoTf6wfCxYhoxf6-fBxY" ..
    "hpNf7MfAwYhpnf7ae_tYhp9f7oe-qYhqQf72e9mYhqff8Ee8hYhqsf8Se7bYhq2f8ge6VYhq9f8ue5OYhrBf87e4HYhrBf9Je3AY" ..
    "hq_f9Xe16Yhq5f9le0zYhqwf9zeztYhqjf-BeynYhqUf-PexiYhqCf-eewdYhptf-tevZYhpVf-9euXYho6f_MetVYhocf_aesVY" ..
    "hn7f_oerWYhnXf_2eqZYhmxgAEepdYhmIgASeojYhldgAgenrYhkvgAuem1Yhj_gA8emBYhjNgBKelPYhiYgBYekfYhhigBmejyY" ..
    "hgpgB0ejIYhfugCCeigYheygCQeh6Yhd1gCeehXYhc1gCseg3Yhb1gC6egaYhazgDHef_YhZwgDVefoYhYsgDjefUYhXogDxefCY" ..
    "hWigD_ee0YhVcgEOeeoYhUWgEeeegYhTPgEueebYhSIgE8eeaYhRBgFKeebYhP7gFYeefYhO0gFmeenYhNugF0eeyYhMpgGCefAY",
    "",
    "" },
  [31] = { "lap", 300, 300, 300,
    "g6ygDwfjoYg5pgEAfjVYg4fgEQfjBYg3VgEffitYg2LgEtfiZYg1CgE6fiGYgz4gFJfhyYgyugFYfheYgxkgFofhKYgwbgF4fg2Y" ..
    "gvRgGHfgjYguHgGXfgPYgs9gGnff7YgrzgG5ffnYgqqgHIffUYgpggHPffAYgoWgHOfesYgnMgHMfeZYgmDgHNfeFYgk5gHPfdxY" ..
    "gjvgHNfddYgilgHCfdJYghbgGxfc2YggSgGgfciYgfIgGQfcOYgd-gGAfb6Ygc0gFxfbmYgbrgFhfbSYgahgFRfa9YgZXgFCfasY" ..
    "gYMgE1fadYgXAgEpfaSYgV0gEbfaMYgUogELfaMYgTcgD6faSYgSQgDrfaeYgRGgDbfavYgP9gDNfbGYgO2gDDfbhYgNxgDAfcCY" ..
    "gMugDBfcoYgLvgDDfdSYgKzgDDfeBYgJ6gDDfe0YgJFgDDffsYgIVgDDfgmYgHogDDfhlYgHBgDDfimYgGegDDfjqYgGCgDDfkxY" ..
    "gFpgDDfl5YgFSgDDfnCYgE-gDDfoMYgEsgDDfpWYgEYgDCfqgYgEFgDBfrpYgDxgDCfszYgDdgDIft9YgDJgDTfvHYgC1gDffwQY" ..
    "gChgDlfxaYgCOgDofykYgB6gDufzuYgBmgD5f04YgBTgEJf2BYgA_gEaf3LYgArgEqf4VYgAXgE7f5fYgAEgFIf6pYf_wgFOf7yY" ..
    "f_cgFPf88Yf_IgFLf-GYf-0gFAf_QYf-ggEwgAZYf-NgEfgBjYf95gEQgCtYf9lgEAgD3Yf9SgDxgFAYf8-gDigGKYf8qgDTgHUY" ..
    "f8WgDEgIeYf8CgC0gJoYf7vgClgKxYf7bgCWgL7Yf7HgCHgNFYf6zgB4gOPYf6fgBpgPYYf6MgBZgQiYf54gBKgRsYf5kgA7gS2Y" ..
    "f5RgArgUAYf49gAbgVJYf4pgAOgWTYf4VgAHgXdYf4CgACgYnYf3ugAAgZwYf3af__ga6Yf3GgAAgcEYf2ygAAgdOYf2dgAAgeXY" ..
    "f2JgAAgfhYf14gAAggrYf1pgAAgh2Yf1dgAAgjCYf1XgAAgkOYf1YgAAglaYf1egAAgmmYf1qgAAgnyYf17gAAgo8Yf2RgAAgqFY" ..
    "f2tgAAgrMYf3OgAAgsRYf30gAAgtUYf4egAAguTYf5NgAAgvPYf6AgAAgwIYf64gAAgw9Yf7zgAAgxtYf8xgAAgyZYf9ygAAgzBY" ..
    "f-2gAAgzkYf_8gAAg0CYgBFgAAg0aYgCPgAAg0tYgDagAAg07YgEmgAAg1DYgFygAAg1GYgG-gAAg1DYgIKgAAg07YgJVgAAg0tY" ..
    "gKfgAAg0aYgLngAAg0BYgMugAAgzjYgNygAAgzAYgOzgAAgyZYgPxgAAgxsYgQsgAAgw8YgRjgAAgwHYgSWgAAgvOYgTFgAAguSY" ..
    "gTwgAAgtTYgUVgAAgsQYgU1gAAgrLYgVQgAAgqDYgVogAAgo7YgV9gAAgnxYgWQgAAgmnYgWjgAAgldYgW3gAAgkUYgXKgAAgjKY" ..
    "gXegAAgiAYgXygAAgg2YgYGgAAgftYgYagAAgejYgYugAAgdZYgZBgAAgcPYgZVgAAgbGYgZpgAAgZ8YgZ8gAAgYyYgaQgAAgXoY" ..
    "gakgAAgWeYga4gAAgVVYgbLgAAgULYgbfgAAgTBYgbzgAAgR3YgcGgAAgQtYgcZgAAgPjYgcvgAAgOaYgdHgAAgNSYgdjgAAgMLY" ..
    "geDgAAgLFYgepgAAgKDYgfUgAAgJEYggEgAAgIIYgg3gAAgHQYghvgAAgGcYgiqgAAgFrYgjpgAAgE_YgkqgAAgEYYglugAAgD2Y" ..
    "gm1gAAgDZYgn-gAAgDBYgpIgAAgCuYgqTgAAgChYgrfgAAgCZYgsrgAAgCXYgt3gAAgCbYgvDgAAgClYgwOgAAgCzYgxZgAAgDEY" ..
    "gyigAAgDXYgzsgAAgDsYg02gAAgEBYg1_gAAgEUYg3JgAAgEoYg4TgAAgE8Yg5dgAAgFQYg6mgAAgFlYg7wgAAgF4Yg87gAAgGIY" ..
    "g-GgAAgGWYg_SgAAgGfYhAegAAgGhYhBqgAAgGeYhC2gAAgGVYhEBgAAgGGYhFLgAAgFzYhGTgAAgFZYhHZgAAgE7YhIdgAAgEYY" ..
    "hJegAAgDwYhKcgAAgDDYhLWgAAgCSYhMNgAAgBdYhNAgAAgAkYhNugAAf_nYhOYgAAf-oYhO9gAAf9lYhPegAAf8gYhP5gAAf7YY" ..
    "hQPgAAf6PYhQfgAAf5FYhQqgAAf35YhQwgAAf2tYhQwgAAf1gYhQqgAAf0UYhQfgAAfzJYhQPgAAfx-YhP5gAAfw1YhPdgAAfvuY" ..
    "hO9gAAfupYhOYf__ftmYhNuf__fsmYhNAgABfrpYhMNgAFfqwYhLWgANfp7YhKbgAXfpKYhJdgAmfoeYhIcgA3fn2YhHZgBHfnSY" ..
    "hGSgBXfm1YhFKgBnfmcYhEBgB1fmFYhC3gCDflxYhBtgCRflfYhAjgCgflLYg_agCwfk3Yg-QgDAfkkYg9GgDQfkQYg78gDgfj8Y",
    "",
    "" },
  [32] = { "lap", 200, 200, 200,
    "fTegClejrYfUDgCnektYfUpgCoelvYfVQgClemwYfV2gCaenyYfWcgCLeozYfXCgB8ep1YfXogBteq3YfYOgBeer5YfYzgBOes6Y" ..
    "fZZgA_et8YfZ_gAweu-YfalgAhev_YfbLgAQexBYfbxf_-eyDYfcXf_uezFYfc9f_he0GYfdjf_Ue1IYfeJf_Ge2KYfevf-3e3LY" ..
    "ffVf-oe4NYff7f-Ye5PYfghf-Ge6RYfhGf91e7SYfhsf9ne8UYfiSf9ce9WYfi4f9Ue-XYfjef9Ie_ZYfkEf85fAbYfkqf8pfBcY" ..
    "flQf8afCeYfl2f8LfDgYfmcf77fEiYfnCf7sfFjYfnof7dfGlYfoOf7OfHnYfo0f6_fIoYfpaf6wfJqYfqAf6gfKsYfqmf6RfLtY" ..
    "frLf6BfMvYfrxf5yfNxYfsXf5lfOzYfs9f5ZfP0Yftjf5QfQ2YfuJf5LfR4Yfuuf5LfS6YfvUf5NfT8Yfv9f5NfU8Yfwmf5NfV7Y" ..
    "fxTf5NfW4YfyEf5NfXzYfy4f5NfYqYfzvf5NfZdYf0qf5NfaOYf1nf5Nfa7Yf2nf5NfbkYf3of5NfcKYf4sf5NfcsYf5yf5NfdKY" ..
    "f65f5NfdjYf8Cf5Nfd4Yf9Mf5NfeJYf-Xf5NfeWYf_if5NfeeYgAuf5NfeiYgB6f5NfeiYgDGf5NfedYgERf5NfeUYgFcf5NfeGY" ..
    "gGlf5Nfd0YgHuf5NfdeYgI1f5NfdDYgJ6f5NfclYgK-f5NfcCYgL_f5NfbcYgM-f5NfaxYgN7f5NfaEYgO0f5NfZSYgPrf5NfYeY" ..
    "gQff5NfXmYgRPf5NfWrYgR6f5NfVtYgSkf5NfUuYgTMf5NfTtYgTyf5NfSsYgUXf5NfRqYgU9f5NfQoYgVjf5NfPmYgWJf5NfOkY" ..
    "gWuf5NfNjYgXUf5NfMhYgX6f5NfLfYgYgf5NfKdYgZGf5NfJcYgZsf5NfIaYgaSf5NfHYYga4f5NfGXYgbef5NfFVYgcEf5NfETY" ..
    "gcqf5NfDSYgdQf5NfCQYgd2f5NfBOYgecf5NfAMYgfBf5Ne_LYgfnf5Ne-JYggNf5Ne9HYggzf5Ne8GYghZf5Ne7EYgh_f5Ne6CY" ..
    "gilf5Ne5AYgjLf5Ne3_Ygjxf5Ne29YgkXf5Ne17Ygk9f5Ne06Ygljf5Nez4YgmJf5Ney2Ygmvf5Nex1YgnVf5NewzYgn7f5NevxY" ..
    "gohf5NeuvYgpGf5NetuYgpsf5NessYgqSf5NerqYgq4f5NeqpYgref5NepnYgsEf5NeolYgsqf5NenjYgtQf5NemiYgt3f5NelhY" ..
    "gudf5NekfYgvBf5NejcYgvkf5NeiZYgwEf5NehUYgwff5NegNYgw2f5NefFYgxJf5Ned7YgxXf5NecxYgxhf5NebmYgxnf5NeaaY" ..
    "gxof5NeZOYgxkf5NeYCYgxdf5NeW3YgxQf5NeVsYgxAf5NeUiYgwrf5NeTZYgwSf5NeSRYgv1f5NeRLYgvUf5NeQHYguvf5NePFY" ..
    "guGf5NeOFYgtZf5NeNIYgspf5NeMNYgr2f5NeLVYgrAf5NeKgYgqGf5NeJvYgpKf5MeJBYgoLf5MeIWYgnKf5NeHwYgmGf5PeHNY" ..
    "glBf5SeGuYgj6f5aeGUYgiyf5oeF9Yghof55eFqYggdf6JeFdYgfSf6YeFUYgeGf6neFPYgc6f62eFMYgbvf7FeFMYgajf7UeFNY" ..
    "gZXf7keFNYgYLf7zeFNYgW_f8CeFNYgVzf8ReFNYgUnf8geFNYgTcf8veFNYgSQf8_eFNYgREf9OeFNYgP4f9deFNYgOsf9seFNY" ..
    "gNgf97eFNYgMUf-LeFNYgLIf-aeFNYgJ9f-peFNYgIxf-4eFNYgHlf_HeFNYgGZf_WeFNYgFNf_meFNYgEBf_1eFNYgC1gAEeFNY" ..
    "gBpgATeFNYgAegAieFNYf_SgAxeFNYf-GgBBeFNYf86gBQeFNYf7ugBgeFNYf6igBveFNYf5WgB8eFNYf4LgCHeFNYf2_gCSeFNY" ..
    "f1zgCheFNYf0ngCyeFNYfzbgDAeFNYfyPgDHeFNYfxDgDIeFNYfv3gDLeFNYfusgDXeFNYftggDpeFNYfsUgD4eFNYfrIgD_eFNY" ..
    "fp8gEBeFNYfowgEDeFNYfnkgEKeFMYfmYgESeFMYflNgEYeFNYfkBgEZeFQYfi1gEZeFWYfhqgEYeFfYfgggEYeFuYffWgEYeGBY" ..
    "feOgEYeGZYfdHgEZeG1YfcCgEbeHUYfa_gEdeH4YfZ_gEfeIfYfZAgEheJKYfYFgEeeJ5YfXMgESeKrYfWWgECeLhYfVjgDxeMaY" ..
    "fU0gDheNVYfUIgDSeOTYfTggDEePTYfS8gC3eQWYfScgCteRaYfR_gCleShYfRngCjeTpYfRUgCkeUyYfREgCleV8YfQ5gCleXHY" ..
    "fQygCleYTYfQwgCleZfYfQygClearYfQ4gCleb2YfRDgCledBYfRTgCleeMYfRmgClefVYfR-gClegdYfSagClehjYfS7gCleioY",
    "",
    "" },
  [35] = { "lap", 300, 300, 300,
    "g50f6shBoYg4tf6shBpYg3mf6shBpYg2ff6shBoYg1Yf6shBoYg0Sf6shBoYgzLf6shBoYgyEf6shBoYgw9f6shBoYgv2f6shBoY" ..
    "guvf6shBoYgtof6shBoYgshf6shBoYgraf6shBoYgqUf6shBoYgpNf6shBoYgoGf6shBoYgm_f6shBoYgl4f6shBoYgkxf6shBoY" ..
    "gjqf6shBoYgijf6shBoYghcf6shBoYggWf6shBoYgfPf6shBoYgeIf6shBoYgdBf6shBoYgb6f6shBoYgazf6shBoYgZsf6shBoY" ..
    "gYlf6shBoYgXef6shBoYgWYf6shBoYgVRf6shBoYgUKf6shBoYgTDf6shBoYgR8f6shBoYgQ1f6shBoYgPuf6shBoYgOnf6shBoY" ..
    "gNgf6shBoYgMaf6shBoYgLTf6shBoYgKMf6shBoYgJFf6shBoYgH-f6shBoYgG3f6shBoYgFwf6shBoYgEpf6shBoYgDif6shBoY" ..
    "gCbf6shBoYgBVf6shBoYgAOf6shBpYf_Hf6shBpYf-Af6shBnYf85f6shBkYf7yf6shBeYf6sf6shBWYf5mf6shBJYf4hf6shA6Y" ..
    "f3df6shAoYf2Zf6shATYf1Wf6sg_7Yf0Vf6sg_fYfzVf6sg_BYfyWf6sg-gYfxZf6sg99Yfwdf6sg9WYfvjf6sg8tYfurf6sg8CY" ..
    "ft1f6sg7UYftBf6sg6kYfsPf6sg5xYfrgf6sg49Yfqzf6sg4GYfqIf6sg3NYfpgf6sg2TYfo7f6sg1XYfoYf6sg0ZYfn4f6sgzZY" ..
    "fnbf6sgyZYfnBf6sgxXYfmqf6sgwUYfmVf6sgvQYfmEf6sguLYfl2f6sgtGYflrf6sgsAYfljf6sgq5Yflef6sgpzYflcf6sgosY" ..
    "fldf6sgnlYflif6rgmeYflqf6sglYYfl1f6tgkSYfmCf6ugjMYfmTf6ygiHYfmnf67ghDYfm-f7JggAYfnYf7Yge-Yfn1f7ngd9Y" ..
    "foVf71gc-Yfo3f8DgcAYfpcf8RgbEYfqEf8fgaJYfquf8tgZQYfrbf87gYZYfsKf9JgXkYfs8f9XgWyYftvf9lgWBYfulf9zgVTY" ..
    "fvdf-AgUnYfwXf-OgT-YfxSf-cgTXYfyPf-qgSzYfzOf-4gSSYf0Of_GgR0Yf1Pf_WgRYYf2Sf_mgRAYf3Vf_1gQqYf4agAEgQYY" ..
    "f5fgARgQIYf6lgAfgP8Yf7rgAtgPyYf8xgA7gPtYf94gBJgPpYf-_gBXgPnYgAGgBlgPnYgBNgBzgPoYgCUgCCgPoYgDbgCQgPoY" ..
    "gEigCegPoYgFogCsgPoYgGvgC6gPoYgH2gDIgPoYgI9gDXgPpYgKEgDlgPpYgLLgDzgPoYgMSgEBgPkYgNYgEOgPfYgOegEYgPVY" ..
    "gPkgEegPGYgQogElgO0YgRsgE0gOeYgStgFFgODYgTvgFRgNpYgUxgFXgNPYgV0gFbgM2YgW3gFegMhYgX8gFfgMQYgZCgFfgMEY" ..
    "gaIgFegL7YgbPgFegL2YgcWgFegL1YgddgFegL3YgejgFegL-YgfpgFegMIYggvgFegMWYghzgFegMoYgi2gFegNAYgj4gFegNZY" ..
    "gk6gFegNzYgl8gFcgONYgm-gFcgOnYgoCgFigO8YgpHgFtgPMYgqNgF6gPZYgrTgGIgPhYgsagGYgPmYgthgGngPoYguogG1gPpY" ..
    "gvugHDgPoYgw1gHSgPoYgx8gHigPoYgzDgHwgPoYg0KgH3gPoYg1RgH5gPoYg2YgH2gPoYg3fgHtgPoYg4mgHdgPnYg5sgHNgPoY" ..
    "g6zgG_gPrYg76gGygPvYg9BgGkgP1Yg-HgGWgQAYg_MgGIgQOYhARgF6gQfYhBVgFrgQyYhCYgFcgRJYhDagFMgRjYhEbgE9gR_Y" ..
    "hFbgEugSfYhGZgEhgTBYhHVgETgTmYhIQgEFgUOYhJJgD3gU4YhKAgDpgVlYhK1gDbgWUYhLogDNgXFYhMYgC_gX5YhNHgCxgYuY" ..
    "hNygCjgZmYhOcgCVgagYhPCgCHgbbYhPmgB5gcYYhQIgBrgdXYhQmgBdgeXYhRCgBQgfYYhRbgBCggaYhRxgA0gheYhSEgAkgiiY" ..
    "hSTgAVgjnYhSggAFgktYhSpf_2glzYhSwf_ogm6YhSzf_bgoBYhSzf_NgpIYhSwf-_gqOYhSqf-xgrVYhShf-jgsbYhSVf-VgthY" ..
    "hSFf-HgumYhRzf95gvrYhRdf9rgwuYhRFf9dgxxYhQpf9PgyyYhQLf9BgzyYhPqf8zg0xYhPGf8lg1uYhOgf8Xg2qYhN3f8Jg3kY" ..
    "hNMf77g4cYhMef7tg5SYhLtf7eg6FYhK6f7Qg63YhKGf7Eg7mYhJPf66g8TYhIWf6yg8-YhHbf6sg9mYhGff6qg-LYhFhf6rg-uY" ..
    "hEif6sg_NYhDhf6sg_qYhCff6shAEYhBcf6shAbYhAYf6shAvYg_Uf6shBBYg-Of6shBPYg9If6shBaYg8Cf6shBhYg67f6shBlY",
    "",
    "" },
  [36] = { "lap", 300, 300, 300,
    "ggYgOdemgYghOgOaenWYgiEgOceoMYgi6gOdepCYgjwgOdep4YgkmgOdequYglcgOderkYgmSgOdesaYgnIgOdetQYgn-gOdeuGY" ..
    "go0gOdeu8YgpqgOdevyYgqggOdewoYgrWgOdexeYgsMgOdeyUYgtCgOdezKYgt4gOce0AYguugOde02YgvkgOfe1sYgwagOje2iY" ..
    "gxQgOne3YYgyGgOpe4OYgy8gOre5EYgzygOne56Yg0ogObe6wYg1egOKe7mYg2UgN5e8cYg3LgNpe9RYg4CgNZe-HYg42gNKe-_Y" ..
    "g5ogM8e_4Yg6YgMtfA0Yg7DgMefBzYg7ogMOfC1Yg8JgL-fD6Yg8lgLufFBYg87gLffGKYg9MgLRfHVYg9YgLCfIgYg9egKyfJsY" ..
    "g9fgKhfK5Yg9agKRfMFYg9PgKCfNRYg8_gJ0fObYg8qgJlfPlYg8PgJWfQsYg7vgJFfRxYg7KgI4fS0Yg6ggIyfT0Yg5xgIyfUwY" ..
    "g4_gI1fVqYg4MgI1fWiYg3WgI1fXYYg2fgI1fYNYg1pgI1fZDYg0zgI1fZ5Ygz9gI1fawYgzHgI1fblYgyRgI1fcbYgxbgI1fdRY" ..
    "gwlgI1feHYgvvgI1fe9Ygu5gI1ffzYguDgI1fgpYgtNgI0fhfYgsXgI0fiWYgrhgI4fjMYgqrgI-fkCYgp1gJHfk4Ygo_gJUfluY" ..
    "goJgJjfmjYgnTgJ0fnZYgmdgKDfoPYglngKSfpFYgkxgKhfp7Ygj7gKwfqxYgjFgLAfroYgiPgLPfseYghZgLeftUYggjgLtfuKY" ..
    "gftgL8fu_Yge3gMLfv1YgeBgMbfwrYgdLgMqfxhYgcVgM5fyXYgbfgNIfzNYgapgNXf0DYgZzgNnf06YgY9gN2f1wYgYHgOFf2mY" ..
    "gXRgOUf3cYgWbgOjf4SYgVkgOyf5IYgUugPBf5-YgT4gPQf60YgTCgPgf7qYgSNgPxf8gYgRXgQCf9WYgQhgQTf-MYgPrgQkf_DY" ..
    "gO2gQ0f_5YgN-gQ-gAtYgNFgRAgBgYgMJgQ-gCPYgLKgQ9gC6YgKHgQ-gDgYgJCgQ-gEAYgH7gQ7gEcYgGygQzgEzYgFogQrgFEY" ..
    "gEcgQogFPYgDQgQogFVYgCEgQpgFWYgA4gQpgFRYf_sgQpgFGYf-hgQpgE2Yf9YgQpgEhYf8RgQpgEGYf7LgQpgDnYf6IgQpgDCY" ..
    "f5IgQpgCYYf4LgQpgBqYf3SgQpgA4Yf2cgQpgABYf1rgQpf_HYf0-gQof-JYf0VgQof9JYfzygQqf8FYfzTgQwf6_Yfy5gQ2f53Y" ..
    "fylgQ5f4uYfyWgQ5f3jYfyNgQ4f2XYfyJgQ5f1LYfyLgQ7fz-YfySgQ6fyyYfyegQxfxnYfyxgQhfwdYfzIgQPfvUYfzlgP_fuOY" ..
    "f0HgPvftJYf0ugPgfsHYf1agPOfrJYf2KgO9fqOYf29gOxfpVYf3ygOufoeYf4pgOwfnpYf5fgOxfmzYf6VgOxfl9Yf7LgOxflHY" ..
    "f8BgOxfkRYf83gOxfjbYf9tgOxfilYf-jgOxfhvYf_ZgOxfg5YgAPgOxfgDYgBFgOxffNYgB7gOxfeXYgCxgOxfdhYgDngOwfcrY" ..
    "gEdgOufb1YgFTgOwfa_YgGJgO6faJYgG_gPJfZTYgH1gPZfYdYgIsgPofXoYgJjgP4fWyYgKXgQIfV7YgLJgQYfVBYgL6gQnfUGY" ..
    "gMlgQzfTHYgNLgQ7fSFYgNtgQ_fRBYgOJgRCfP6YgOggRDfOxYgOxgRDfNmYgO9gRCfMbYgPEgRCfLPYgPFgRCfKCYgPAgRCfI2Y" ..
    "gO2gRCfHrYgOngRCfGgYgOSgRCfFWYgN4gRDfEPYgNZgRFfDJYgM0gREfCGYgMLgQ8fBGYgLcgQtfAJYgKrgQde_PYgJ3gQNe-XY" ..
    "gJBgP-e9hYgIKgPve8sYgHUgPfe72YgGegPQe7AYgFogPBe6KYgEygOye5UYgD7gOie4eYgDFgOTe3pYgCPgOEe2zYgBcgNze16Y" ..
    "gArgNhe1AYf_9gNUe0CYf_VgNPezBYf-ygNQex-Yf-TgNSew4Yf96gNSevvYf9ngNSeumYf9YgNSetbYf9QgNSesPYf9MgNSerDY" ..
    "f9OgNSep2Yf9WgNSeoqYf9jgNSenfYf92gNSemVYf-OgNSelMYf-rgNSekGYf_NgNSejCYf_1gNQeiAYgAggNQehCYgBRgNWegGY" ..
    "gCFgNfefPYgC9gNseebYgD5gN5edsYgE5gOJedBYgF7gOaecbYgG_gOpeb6YgIGgO5ebdYgJPgPJebGYgKZgPXea1YgLlgPkeapY" ..
    "gMxgPyeaiYgN9gQCeahYgPKgQReamYgQVgQheawYgRggQzea_YgSpgREebUYgTxgROebuYgU3gRSecNYgV6gRQecxYgW6gRIedbY" ..
    "gX3gQ5eeJYgYxgQnee7YgZpgQYefvYgafgQKeglYgbUgP8ehcYgcKgPteiSYgdAgPdejIYgd2gPNej-YgesgO7ek0YgfigOqelqY",
    "",
    "" },
  [37] = { "lap", 300, 300, 300,
    "gVGgKUgVGYgVHgKagT6YgVHgKdgSuYgVGgKjgRiYgVGgKwgQXYgVGgLBgPLYgVGgLRgN_YgVGgLigMzYgVGgLzgLnYgVGgL-gKbY" ..
    "gVGgMAgJPYgVGgL-gIDYgVGgL9gG4YgVGgL_gFsYgVGgMAgEgYgVGgL8gDUYgVGgLugCIYgVGgLdgA8YgVGgLNf_wYgVGgK-f-kY" ..
    "gVGgKvf9ZYgVGgKff8NYgVGgKQf7BYgVGgKBf51YgVGgJyf4pYgVGgJjf3dYgVGgJTf2RYgVGgJEf1GYgVGgI1fz6YgVGgImfyuY" ..
    "gVGgIXfxiYgVGgIIfwWYgVGgH4fvKYgVGgHpft-YgVGgHafsyYgVGgHLfrnYgVGgG8fqbYgVGgGtfpPYgVGgGdfoDYgVGgGOfm3Y" ..
    "gVGgF9flrYgVGgFtfkfYgVGgFlfjTYgVGgFjfiIYgVGgFjfg8YgVGgFjffwYgVHgFmfekYgVHgFlfdYYgVEgFdfcMYgVAgFOfbBY" ..
    "gU4gE9fZ1YgUqgEtfYqYgUYgEefXhYgUCgEPfWYYgTogEAfVRYgTKgDxfULYgSogDifTIYgSBgDTfSGYgRXgDEfRHYgQqgC1fQKY" ..
    "gP5gCmfPRYgPEgCXfOaYgONgCIfNmYgNSgB5fM2YgMVgBqfMJYgLWgBbfLfYgKUgBMfK6YgJQgA9fKYYgIKgAufJ7YgHCgAffJhY" ..
    "gF5gAQfJMYgEwgABfI7YgDlf_yfIuYgCZf_jfImYgBOf_UfIiYgACf_EfIjYf-2f-zfIoYf9rf-ifIxYf8gf-SfI_Yf7Xf-DfJRY" ..
    "f6Of90fJoYf5Hf9lfKDYf4Cf9WfKiYf2-f9HfLEYf17f84fLoYf06f8pfMOYfz5f8afM1Yfy3f8KfNbYfx1f75fOBYfw0f7rfOnY" ..
    "fvyf7hfPNYfuwf7afPzYftvf7VfQZYfstf7TfQ_Yfrrf7TfRlYfqpf7UfSLYfpof7UfSwYfomf7UfTWYfnkf7UfT8Yfmjf7UfUiY" ..
    "flhf7UfVIYfkff7UfVuYfjdf7UfWUYficf7UfW6Yfhaf7UfXgYfgYf7UfYGYffXf7UfYsYfeVf7UfZSYfdTf7UfZ4YfcSf7UfaeY" ..
    "fbQf7UfbEYfaOf7UfbqYfZMf7UfcQYfYLf7Ufc1YfXJf7UfdbYfWHf7UfeBYfVGf7UfenYfUEf7UffNYfTCf7UffzYfSAf7UfgZY" ..
    "fQ_f7Ufg_YfP9f7UfhlYfO7f7UfiLYfN6f7UfixYfM4f7UfjXYfL2f7Ufj9YfK0f7UfkjYfJzf7UflIYfIxf7UfluYfHvf7UfmUY" ..
    "fGtf7Ufm5YfFsf7UfnhYfEtf7UfoKYfDvf7Ufo2YfCzf7UfplYfB7f7UfqYYfBHf7UfrPYfAVf7UfsIYe_nf7UftEYe-8f7UfuDY" ..
    "e-Vf7UfvEYe9yf7UfwIYe9Tf7UfxNYe84f7UfyUYe8hf7UfzcYe8Pf7Uf0mYe8Bf7Uf1wYe73f7Uf27Ye7yf7Uf4HYe7xf7Uf5TY" ..
    "e70f7Uf6fYe78f7Uf7qYe8If7Uf81Ye8Zf7Uf9_Ye8tf7Uf_IYe9Gf7UgAQYe9kf7UgBWYe-Ff7UgCaYe-qf7UgDcYe_Tf7UgEcY" ..
    "fAAf7UgFZYfAwf7UgGUYfBjf7UgHLYfCaf7UgIAYfDUf7UgIyYfERf7UgJfYfFQf7UgKJYfGQf7UgKxYfHRf7UgLYYfITf7UgL9Y" ..
    "fJVf7UgMiYfKXf7UgNIYfLZf7UgNuYfMaf7UgOUYfNcf7UgO6YfOef7UgPgYfPgf7UgQGYfQhf7UgQsYfRjf7UgRSYfSlf7UgR4Y" ..
    "fTmf7UgSeYfUof7UgTEYfVqf7UgTqYfWrf7TgUQYfXtf7TgU1YfYvf7VgVbYfZxf7WgWBYfayf7bgWnYfb0f7kgXNYfc2f70gXzY" ..
    "fd3f8FgYZYfe5f8UgY_Yff7f8jgZlYfg8f8zgaLYfh-f9CgaxYfjAf9RgbXYfkCf9ggb9YflDf9vgcjYfmFf9-gdJYfnHf-OgdvY" ..
    "foIf-dgeVYfpKf-sge6YfqMf-7gfgYfrOf_KggGYfsPf_ZggsYftRf_pghSYfuTf_4gh4YfvUgAHgieYfwWgAWgjEYfxYgAlgjqY" ..
    "fyZgA1gkQYfzbgBEgk2Yf0dgBTglcYf1egBigmDYf2ggBxgmoYf3kgCAgnLYf4ogCPgnsYf5ugCegoJYf62gCtgohYf7_gC8go1Y" ..
    "f9JgDMgpFYf-UgDbgpRYf_ggDqgpXYgArgD5gpaYgB3gEIgpYYgDDgEWgpSYgEOgEmgpHYgFYgE2go4YgGigFHgolYgHqgFYgoNY" ..
    "gIwgFngnyYgJ1gF2gnSYgK4gGFgmuYgL5gGUgmHYgM3gGjglbYgNzgGygksYgOsgHBgj6YgPhgHQgjEYgQUgHfgiMYgRDgHughRY" ..
    "gRvgH9ggTYgSXgINgfSYgS7gIcgePYgTbgIrgdLYgT3gI6gcEYgUPgJJga8YgUjgJYgZzYgUygJngYpYgU9gJ3gXdYgVCgKHgWSY",
    "",
    "" },
}
-- ROADS END

-- A track: its kind ("lap" or "end"), its scale x, y, z in hundredths, its line, its decks and its shortcuts as text
-- (make_roads.py says how a line is written). A road has no decks and no shortcuts.
local ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
local VALUE = {}
for i = 1, #ALPHABET do
  VALUE[string.byte(ALPHABET, i)] = i - 1
end

local function three(s, i)
  local a, b, c = string.byte(s, i, i + 2)
  return ((VALUE[a] * 64 + VALUE[b]) * 64 + VALUE[c] - 131072) * 2
end

local function one(s, i)
  return VALUE[string.byte(s, i)] * 8
end

local function line_of(s)
  local out = {}
  for i = 1, #s - 9, 10 do
    out[#out + 1] = three(s, i)
    out[#out + 1] = three(s, i + 3)
    out[#out + 1] = three(s, i + 6)
    out[#out + 1] = one(s, i + 9)
  end
  return out
end

-- The line the other way. A lap keeps its first point, the start.
local function reversed(line, lap)
  local out, n = {}, #line // 4
  for k = 0, n - 1 do
    local from = lap and (n - k) % n or n - 1 - k
    for j = 1, 4 do
      out[k * 4 + j] = line[from * 4 + j]
    end
  end
  return out
end

-- The shortcuts: the points where each leaves and rejoins the line, from 0, and its half width. The other way, the
-- line's points are numbered the other way too.
local function cuts_of(s, n, lap, reverse)
  local out = {}
  for i = 1, #s - 4, 5 do
    local a = VALUE[string.byte(s, i)] * 64 + VALUE[string.byte(s, i + 1)]
    local b = VALUE[string.byte(s, i + 2)] * 64 + VALUE[string.byte(s, i + 3)]
    if reverse then
      a, b = (lap and n or n - 1) - b, (lap and n or n - 1) - a
    end
    out[#out + 1] = a
    out[#out + 1] = b
    out[#out + 1] = one(s, i + 4)
  end
  return out
end

local function decks_of(s)
  local out = {}
  for i = 1, #s - 18, 19 do
    for k = 0, 5 do
      out[#out + 1] = three(s, i + k * 3)
    end
    out[#out + 1] = one(s, i + 18)
  end
  return out
end

-- One part line's bonus from a packed number: place 0, 1 or 2.
local function part(v, place)
  local b = (v >> (6 * place)) & 63
  return b > 60 and 60 or b
end

-- The track after a level's in the session's order of tracks. The order is every track once, shuffled with the
-- session's seed: the same on every machine, and never the same track twice in a row.
local function next_road(level)
  local order = {}
  for id = 0, 39 do
    if ROADS[id] then
      order[#order + 1] = id
    end
  end
  local x = game.seed() & 0x7FFFFFFF
  for k = #order, 2, -1 do
    x = (x * 1103515245 + 12345) & 0x7FFFFFFF
    local j = (x >> 8) % k + 1
    order[k], order[j] = order[j], order[k]
  end
  for k = 1, #order do
    if order[k] == level then
      return order[k % #order + 1]
    end
  end
  return order[1]
end

-- The rules that the field was made with.
local made

-- Each player's racer in the last select, 1 to 24, from the session's values: six players to a value, 5 bits each.
local function last_picks()
  local out = {}
  for p = 0, 15 do
    local r = (game.session(p // 6) >> (5 * (p % 6))) & 31
    out[p + 1] = r > 24 and 0 or r
  end
  return out
end

-- The racers of this level's select, for the next level's.
local kept = false
local function keep_picks()
  if kept then
    return
  end
  kept = true
  local picks = game.pod_pick(30)
  for key = 0, 2 do
    local v = 0
    for p = key * 6, math.min(key * 6 + 5, 15) do
      v = v | (picks[p + 1] << (5 * (p % 6)))
    end
    local was = game.session(key)
    if v ~= was then
      game.add_session(key, v - was)
    end
  end
end

function on_frame()
  local road = ROADS[game.level()]
  local track = road
  if not track then
    game.pod(false)
    return
  end
  -- The level starts again at the track's scale, and the script with it.
  local x, y, z = game.scale()
  if x ~= track[2] or y ~= track[3] or z ~= track[4] then
    game.set_scale(track[2], track[3], track[4])
    return
  end
  local laps = game.option(0, "LAPS", 3, 1, 9, 1)
  local bots = game.option(1, "BOTS", 7, 0, 15, 1)
  local difficulty = game.option(2, "DIFFICULTY", 2, 1, 4, 1, "ROOKIE|PRO|ACE|WIZARD")
  local reverse = game.option(3, "REVERSE", 0, 0, 1, 1, "OFF|ON")
  -- The tournament's racer (1 to 24, 0 for the racer select) and its parts: each stat's bonus.
  local racer = game.option(4, "_RACER", 0, 0, 24, 1)
  -- The seven part lines' bonuses (0 to 60 each), three to a number: thrusters, intakes, fins; skids, flaps,
  -- radiators; patch kits.
  local p1 = game.option(5, "_PARTS 1", 0, 0, 262143, 1)
  local p2 = game.option(6, "_PARTS 2", 0, 0, 262143, 1)
  local p3 = game.option(7, "_PARTS 3", 0, 0, 63, 1)
  local parts = {
    part(p1, 0), part(p1, 1), part(p1, 2),
    part(p2, 0), part(p2, 1), part(p2, 2),
    part(p3, 0),
  }
  -- The seconds the results show before the next race starts by itself on another track; 0 for never.
  local auto = game.option(8, "AUTO NEXT", 20, 0, 60, 5, "S")
  -- The mode: 0 the race, 1 Garib Dash, 2 Ball Run, 3 Last Glove, 4 a race of 16 computer racers to watch.
  local mode = game.option(12, "MODE", 0, 0, 4, 1, "RACE|GARIB DASH|BALL RUN|LAST GLOVE|WATCH")
  -- Online: the highest grade at which each player's own parts count. 1 is stock parts for everyone.
  local grade = game.option(13, "TOP GRADE", 6, 1, 6, 1)
  -- The tournament's hidden garib bag. The tournament sets it: the menus don't show it.
  local bag = game.option(9, "_BAG", 0, 0, 1, 1)
  -- The players' cheats as flags (codes.md); a mirrored track.
  local cheats = game.option(14, "CHEATS", 0, 0, 31, 1, "INVINCIBLE+ENDLESS BOOST+AUTOPILOT+BIG HEADS+LINE VIEW")
  local mirror = game.option(15, "MIRROR", 0, 0, 1, 1, "OFF|ON")
  -- The race takes the rules when its field is made. A rule that changes on the racer select makes the field again.
  local rules = table.concat({laps, bots, difficulty, reverse, mode, grade, cheats, mirror}, " ")
  if game.pod_phase() == 5 and rules ~= made then
    game.pod(false)
    return
  end
  if game.pod_phase() == 0 then
    local first = not made
    made = rules
    local line = line_of(track[5])
    if reverse == 1 then
      line = reversed(line, track[1] == "lap")
    end
    game.pod_road(road ~= nil)
    game.pod_line(line, track[1] == "lap")
    game.pod_decks(decks_of(track[6]))
    game.pod_cuts(cuts_of(track[7], #line // 4, track[1] == "lap", reverse == 1))
    game.pod_mode(mode)
    game.pod_parts(grade)
    game.pod_cheats(cheats)
    game.pod_bag(bag == 1)
    game.pod_mirror(mirror == 1)
    if mode == 4 then
      game.pod_pick(0)
    elseif racer > 0 then
      game.pod_racer(0, racer - 1, parts)
      game.pod_pick(0)
    else
      -- The racer select: 30 seconds at most. The level's first one starts at each player's racer of the level before.
      game.pod_pick(30, 0, first and last_picks() or nil)
    end
  elseif game.pod_phase() == 2 and mode ~= 4 and racer == 0 then
    keep_picks()
  end
  game.pod(true, track[1] == "lap" and laps or 1, bots, difficulty)
  game.pod_auto(auto)
  if auto > 0 and game.pod_over() then
    game.pod_next(next_road(game.level()))
  end
end
