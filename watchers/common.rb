# Common functions for watchdog.rb and camera.rb
require 'thread'
require 'rubygems'
require 'json'
require 'mqtt'
require 'net/http'
Thread.abort_on_exception = true

class Float
  def pretty_dt
    dt = self.to_i
    if (dt < 60)
      "#{dt} seconds"
    elsif (dt < 3600)
      "#{dt / 60} minutes and #{dt % 60} seconds"
    elsif (dt < 86400)
      dt = dt / 60
      "#{dt / 60} hours and #{dt % 60} minutes"
    else
      "#{dt / 86400} days and #{(dt / 3600) % 24} hours"
    end
  end
end

def load_config(file)
  JSON.load_file(file) or raise "can not parse configuration file"
end

def mqtt_connect(config)
  server = config['mqtt_server'] or raise "mqtt_server not set"
  MQTT::Client.connect(server) or raise 'can not connect to ' + server
end

# dnsmasq leases file: mac => { expiry, ip, host }
def read_leases(file)
  leases = {}
  File.foreach(file) do |l|
    expiry, mac, ip, host = l.split
    leases[mac.downcase] = { 'expiry' => expiry.to_i, 'ip' => ip, 'host' => host }
  end
  leases
rescue Errno::ENOENT
  {}
end

# queued messages to stderr, Telegram and (only when a priority is given) Pushover,
# optionally with a photo
class Notifier
  def initialize(config, delay = 10)
    @tg = (config['telegram'] and config['telegram']['enabled']) ? config['telegram'] : nil
    @po = (config['pushover'] and config['pushover']['enabled']) ? config['pushover'] : nil
    @delay = delay
    @queue = Queue.new
    Thread.new { sender }
  end

  # priority: nil (Telegram only), 'urgent' (Pushover emergency) or 'default' (Pushover normal)
  def msg(text, photo = nil, priority = nil)
    @queue.push [text, photo, priority]
  end

  def telegram(text, photo)
    if photo and File.exist? photo
      uri = URI("https://api.telegram.org/bot#{@tg['token']}/sendPhoto")
      req = Net::HTTP::Post.new(uri)
      req.set_form([['chat_id', @tg['chat_id'].to_s], ['caption', text], ['photo', File.open(photo)]], 'multipart/form-data')
      Net::HTTP.start(uri.host, uri.port, use_ssl: true) { |h| h.request req }
    else
      Net::HTTP.post_form(URI("https://api.telegram.org/bot#{@tg['token']}/sendMessage"), 'chat_id' => @tg['chat_id'], 'text'=> text, 'disable_notification' => false)
    end
  rescue => e
    warn "telegram error: #{e}"
  end

  def pushover(text, photo, priority)
    form = [['token', @po['token']], ['user', @po['user']], ['message', text]]
    if priority == 'urgent'
      form += [['priority', '2'], ['retry', (@po['retry'] or 30).to_s], ['expire', (@po['expire'] or 3600).to_s], ['sound', (@po['sound'] or 'persistent')]]
    end
    form << ['attachment', File.open(photo)] if photo and File.exist? photo and File.size(photo) <= 5242880
    uri = URI('https://api.pushover.net/1/messages.json')
    req = Net::HTTP::Post.new(uri)
    req.set_form(form, 'multipart/form-data')
    res = Net::HTTP.start(uri.host, uri.port, use_ssl: true) { |h| h.request req }
    warn "pushover error: #{res.body}" unless res.is_a? Net::HTTPSuccess
  rescue => e
    warn "pushover error: #{e}"
  end

  def deliver(text, photo, priority)
    warn Time.now.strftime("%d/%m %H:%M: ") + text + "\n"
    telegram text, photo if @tg
    pushover text, photo, priority if @po and priority
  end

  def sender
    while true do
      text, photo, priority = @queue.pop
      deliver text, photo, priority
      sleep @delay
    end
  end
end

# exits when the config file, the script or this library change
class Watcher
  def initialize(file, tg)
    @files = [file, $0, __FILE__]
    @mtimes = @files.map { |f| File.mtime f }
    @tg = tg
  end

  def run
    loop do
      @files.each_with_index do |f, i|
        if File.mtime(f) != @mtimes[i]
          @tg.msg "#{File.basename f} modified, exiting..."
          sleep 1
          exit
        end
      end
      sleep 11
    end
  end
end
